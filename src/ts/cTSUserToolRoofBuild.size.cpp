// Putting roofs up and taking them down, for the roof tool (src/ts/cTSUserToolRoof.h). Built for size, as the original is.
#include "ts/cTSUserToolRoof.h"

#include "compgeom/CompGeom.h"
#include "rz/StaticGetters2.h" // GetCachedSingletonB
#include "sg/SgSystemService.h"
#include "sg/cSceneManager.h"
#include "ts/UndoRecords.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cTSUserToolUndoableFloorPattern.h"
#include "ui/cTSMainToolbar.h"
#include "world/DeckFoundationHelpers.h" // QuarterOf
#include "world/FloorLayingRules.h"
#include "world/RoofHelpers.h"
#include "world/WallPlacementShapes.h"
#include "world/WorldHeights.h"
#include "world/WorldIterators.h"
#include "world/WorldLotQueries.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/cWorldRoof.h"

#include <cfloat>
#include <vector>

using nGZCompGeom::NearlyEqual;
using nTSWorld::cIWorldDB;
using nTSWorld::cIWorldRoof;
using nTSWorld::LayerVertex;
using nTSWorld::tRoofCorner;
using nTSWorld::WorldPoint;
using nTSWorld::WorldTile;
using ObjectPlacement::kOnGround;
using ObjectPlacement::Vec3;
using worlditer::TileCoord;

namespace {

// SnapErrorReport codes.
enum Fault : int32_t {
    kLevelTooHigh = 0x06,
    kGroundNotLevel = 0x0f,
    kNoSuchArea = 0x7c,
};

// ShowSnapErrors' flag, which does nothing.
constexpr uint32_t kActionFault = 1;
constexpr uint32_t kPlacementFault = 2;

cIWorldRoof *Roofs() { return static_cast<cIWorldRoof *>(worldsvc::GetWorldDB()->GetRoofs()); }

const Vec3 &AsVector(const LayerVertex &vertex) { return reinterpret_cast<const Vec3 &>(vertex); }

tRoofCorner CornerAt(const LayerVertex &vertex) { return {vertex.x, vertex.y, static_cast<uint32_t>(vertex.level)}; }

float GroundHeightAt(const LayerVertex &vertex)
{
    const WorldPoint point{vertex.x, vertex.y, vertex.level};
    return static_cast<float>(worldheights::GroundHeightAt(&point));
}

} // namespace

// ==== building ====

bool cTSUserToolRoof::HasDragExtent() const
{
    const auto isAtEnd = [this](const LayerVertex &position) {
        return position.level == mEnd.level && NearlyEqual(position.x, mEnd.x) && NearlyEqual(position.y, mEnd.y);
    };
    return !isAtEnd(mStart) && !isAtEnd(LayerVertex{});
}

void cTSUserToolRoof::Refuse(int32_t fault, const LayerVertex &position, uint32_t flag)
{
    SnapState report;
    report.Add(ObjectPlacement::SnapErrorReport(fault, kOnGround, AsVector(position)));
    UserToolBuyBuildHelpers::ShowSnapErrors(this, &report, flag);
}

// 0x6a30cb
void cTSUserToolRoof::BuildRoof()
{
    const auto giveUp = [this](int32_t fault, const LayerVertex &position, uint32_t flag) {
        Refuse(fault, position, flag);
        ClearPreview();
    };
    if (!HasDragExtent()) return giveUp(kNoSuchArea, mStart, kActionFault);
    if (GroundHeightAt(mStart) != GroundHeightAt(mEnd)) {
        return giveUp(kGroundNotLevel, {mEnd.x, mEnd.y, mStart.level}, kPlacementFault);
    }
    // A mansard is a storey: its top is one level up.
    if (RoofTypeFor(mKind, mStart, mEnd) == RoofType::kMansard && worldlot::MinGradeOrDefault() < mStart.level) {
        return giveUp(kLevelTooHigh, mStart, kActionFault);
    }
    RemoveAllTooltips();
    ClearPreview();

    const RoofType type = RoofTypeFor(mDrawnKind, mStart, mEnd);
    const Area area = DragArea();
    int32_t roofId = kNoRoof;
    if (mRoofRecord) {
        const tRoofCorner from = CornerAt(mStart);
        const tRoofCorner to = CornerAt(mEnd);
        roofplacement::AddRoof(&from, &to, static_cast<int32_t>(type), &roofId, mRoofRecord.Get(), true, mPitch,
                               static_cast<uint32_t>(mDrawnKind));
    }

    const auto placeGableWalls = [&] {
        roofplacement::PlaceGableWalls(roofId, area.minX, area.maxX, area.minY, area.maxY, mStart.level,
                                       mRemovedWalls.Get(), mBuiltWalls.Get());
    };
    const auto placeDiagonalGableWalls = [&] {
        roofplacement::PlaceDiagonalGableWalls(roofId, mRemovedWalls.Get(), mBuiltWalls.Get());
    };
    const auto placeDiagonalHighEndWalls = [&] {
        roofplacement::PlaceDiagonalHalfRoofWalls(roofId, mRemovedWalls.Get(), mBuiltWalls.Get());
    };
    switch (type) {
    case RoofType::kTallGable:
    case RoofType::kGable:
    case RoofType::kPagoda: placeGableWalls(); break;
    case RoofType::kHalfGable:
    case RoofType::kHalfPagoda:
        placeGableWalls();
        PlaceHighEndWalls(roofId, area, mStart.level);
        break;
    case RoofType::kHalfHipped: PlaceHighEndWalls(roofId, area, mStart.level); break;
    case RoofType::kDiagonalGable:
    case RoofType::kDiagonalTallGable:
    case RoofType::kDiagonalPagoda: placeDiagonalGableWalls(); break;
    case RoofType::kDiagonalHalfGable:
    case RoofType::kDiagonalHalfPagoda:
        placeDiagonalGableWalls();
        placeDiagonalHighEndWalls();
        break;
    case RoofType::kDiagonalHalfHipped: placeDiagonalHighEndWalls(); break;
    case RoofType::kMansard: LayMansardFloor(); break;
    default: break; // it comes down to the ceiling on every side
    }
}

// 0x6a4349
void cTSUserToolRoof::PlaceHighEndWalls(int32_t roofId, const Area &area, int32_t level)
{
    const std::optional<WallRun> end = HighEnd(*Roofs()->GetRoof(roofId), area, level);
    if (!end) return;
    roofplacement::PlaceStraightWalls(roofId, end->direction, end->count, &end->start, true, mRemovedWalls.Get(),
                                      mBuiltWalls.Get());
}

void cTSUserToolRoof::ShowLevel(int32_t level)
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    if (level - 1 == world->GetMaxLevel()) world->SetLevels(world->GetMinLevel(), level);
    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    auto *const scene = static_cast<nTSSG::cISceneManager *>(nTSSG::GetCachedSceneManager());
    if (toolbar->Level() < level && level <= scene->LastFrame()) toolbar->SetLevel(level);
}

// 0x6a3d6e
void cTSUserToolRoof::LayMansardFloor()
{
    const int32_t level = mEnd.level + 1;
    ShowLevel(level);

    // The slopes are as wide as a wall is high.
    const float slope = worldsvc::GetWorldDB()->GetWallHeight();
    const Area area = DragArea();
    const TileCoord first{static_cast<int32_t>(area.minX + slope), static_cast<int32_t>(area.minY + slope), level};
    const TileCoord last{static_cast<int32_t>(area.maxX - slope - 1.0f), static_cast<int32_t>(area.maxY - slope - 1.0f),
                         level};
    cRZAutoRefCount<cTSUserToolUndoableFloorPattern> floors;
    undorecords::Renew(floors, mUndoManager);
    bool isAnyLaid = false;
    worlditer::TileBoxIterator quarters;
    for (quarters.ConstructQuadrants(&first, &last); !quarters.Done(); quarters.NextQuadrant()) {
        worlditer::TileCoordQuadrant tile;
        const WorldTile quarter = deckfoundation::QuarterOf(*quarters.GetQuadrant(&tile));
        if (!floorrules::CanLayFloor(&quarter, nullptr, nullptr, true)) continue;
        floors->LayFloor(&quarter, &mFloorPattern);
        isAnyLaid = true;
    }
    if (isAnyLaid) {
        UserToolBuyBuildHelpers::AddPostChild(mRoofRecord.Get(), floors.Get());
    } else {
        floors->Shutdown();
    }
}

// 0x6a37ff
bool cTSUserToolRoof::PlaceDormer()
{
    RemoveAllTooltips();
    const int32_t level = mStart.level;
    if (worldlot::MinGradeOrDefault() < level) {
        Refuse(kLevelTooHigh, mStart, kActionFault);
        return false;
    }
    ShowLevel(level + 1);

    // It is two tiles deeper than wide. The corner under the cursor is the one its front starts from; behind it, the way it
    // faces, is the rest.
    const auto width = static_cast<int32_t>(DormerHalfWidth() * 2.0f);
    const int32_t depth = width + 2;
    auto x = static_cast<int32_t>(mStart.x);
    auto y = static_cast<int32_t>(mStart.y);
    const bool isDeepAlongY = mDirection == 0 || mDirection == 4;
    const int32_t sizeX = isDeepAlongY ? width : depth;
    const int32_t sizeY = isDeepAlongY ? depth : width;
    if (mDirection == 2) x -= depth;
    if (mDirection == 4) y -= depth;
    const auto cornerAt = [](int32_t cornerX, int32_t cornerY, int32_t cornerLevel) {
        return LayerVertex{static_cast<float>(cornerX), static_cast<float>(cornerY), cornerLevel};
    };

    const LayerVertex corner = cornerAt(x, y, level);
    const WallRun walls[] = {{0, sizeY, corner},
                             {0, sizeY, cornerAt(x + sizeX, y, level)},
                             {6, sizeX, corner},
                             {6, sizeX, cornerAt(x, y + sizeY, level)}};
    SnapState report;
    bool isPossible = true;
    for (const WallRun &run : walls) {
        if (!CanPlaceDormerWalls(run, &report)) isPossible = false;
    }
    if (!isPossible) {
        UserToolBuyBuildHelpers::ShowSnapErrors(this, &report, kActionFault);
        return false;
    }
    for (const WallRun &run : walls) {
        roofplacement::PlaceStraightWalls(kNoRoof, run.direction, run.count, &run.start, false, mRemovedWalls.Get(),
                                          mBuiltWalls.Get());
    }
    if (!mRoofRecord) return true;

    const bool isGable = mDrawnKind < Kind::kFirstHippedDormer;
    const tRoofCorner from = CornerAt(cornerAt(x, y, level + 1));
    const tRoofCorner to = CornerAt(cornerAt(x + sizeX, y + sizeY, level + 1));
    int32_t roofId = kNoRoof;
    roofplacement::AddRoof(&from, &to, static_cast<int32_t>(isGable ? RoofType::kGable : RoofType::kHipped), &roofId,
                           mRoofRecord.Get(), true, mPitch, static_cast<uint32_t>(mDrawnKind));
    if (!isGable) return true;

    const LayerVertex start = cornerAt(x, y, level + 1);
    const WallRun ridgeAlongX[] = {{0, sizeY, start}, {0, sizeY, cornerAt(x + sizeX, y, level + 1)}};
    const WallRun ridgeAlongY[] = {{6, sizeX, start}, {6, sizeX, cornerAt(x, y + sizeY, level + 1)}};
    for (const WallRun &run : sizeX >= sizeY ? ridgeAlongX : ridgeAlongY) {
        roofplacement::PlaceStraightWalls(roofId, run.direction, run.count, &run.start, true, mRemovedWalls.Get(),
                                          mBuiltWalls.Get());
    }
    return true;
}

// ==== removing ====

// 0x6a7c88
bool cTSUserToolRoof::RemoveRoofAt(int32_t roofId, const fx::Vector3 &point)
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    cIWorldRoof *const roofs = Roofs();
    const nTSWorld::tRoofObject *const roof = roofs->GetRoof(roofId);
    switch (static_cast<RoofType>(roof->mType)) {
    case RoofType::kConical:
    case RoofType::kDome:
    case RoofType::kOctagonal:
    case RoofType::kOctagonalPagoda: // these have no walls
        mRoofRecord->RemoveRoof(static_cast<int32_t>(roof->mRoofId), true);
        return true;
    default: break;
    }

    // Roofs that meet at the point at the same height look like one and go together. Those next to them that have open sides may
    // need walls there now.
    LayerVertex position;
    worldmath::WithTileValue(reinterpret_cast<int32_t *>(&position), reinterpret_cast<const int32_t *>(&point));
    const auto level = static_cast<int32_t>(roof->mLevel);
    const float height = roofs->RoofHeightAt(roofId, position.x, position.y, level, true);
    bool isAnyRemoved = false;
    for (int32_t i = 0; i < 3; ++i) {
        const int32_t nearLevel = level - world->GetMinLevel() - 1 + i;
        if (nearLevel < 0 || nearLevel >= world->GetLevelCount()) continue;
        nTSWorld::RoofIds onLevel;
        roofs->GetRoofIdsOnLevel(&onLevel, nearLevel, false);
        std::vector<int32_t> meeting;
        std::vector<int32_t> others;
        for (const int32_t other : onLevel) {
            const bool isThere = roofs->RoofContainsPoint(other, &position.x);
            const float otherHeight =
                isThere ? roofs->RoofHeightAt(other, position.x, position.y, nearLevel, true) : FLT_MAX;
            if (NearlyEqual(height, otherHeight)) {
                meeting.push_back(other);
            } else if (roofs->HasGableEnds(other)) {
                others.push_back(other);
            }
        }
        SnapState report;
        if (roofplacement::RemoveRoofs(&meeting, &others, mRoofRecord.Get(), mRemovedWalls.Get(), mBuiltWalls.Get(),
                                       &report, true)) {
            isAnyRemoved = true;
        } else if (!report.Reports().empty()) {
            UserToolBuyBuildHelpers::ShowSnapErrors(this, &report, kActionFault);
        }
    }
    return isAnyRemoved;
}
