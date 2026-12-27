// Flights of modular stairs put up between two places (src/world/StairsPlacement.h). Built for size, as the original is.
#include "world/StairsPlacement.h"

#include "compgeom/CompGeom.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "simantics/SimGeometry.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSProductBuildStructures.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSUserToolUndoableFloorElevation.h"
#include "ts/cTSUserToolUndoableModularStairs.h"
#include "world/FloorElevationRules.h"
#include "world/TileCorners.h"
#include "world/WallPlacementShapes.h" // Round
#include "world/WorldHeights.h"
#include "world/WorldLotQueries.h"
#include "world/WorldService.h"
#include "world/WorldStructureQueries.h"
#include "world/cPartitionManager.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>

using nTSWorld::cIPartitionManager;
using nTSWorld::cIWorldDB;
using nTSWorld::WorldPoint;
using nTSWorld::WorldTile;
using ObjectPlacement::SnapErrorReport;
using ObjectPlacement::Vec3;
using worldmath::TileQuadrant;
using worldstructure::WallSegment;

namespace stairsplacement {
namespace {

constexpr int8_t kWholeTile = 0xf;
constexpr int32_t kStepsPerTile = 4;
constexpr float kStepLength = 1.0f / kStepsPerTile;
constexpr float kHalfTile = 0.5f;
constexpr float kDeckHeight = 0.75f; // of a deck of kind 4 above the floor's own height
constexpr float kDeckTolerance = 0.001f;
constexpr float kGroundTolerance = 0.09375f; // half the height of a step
constexpr float kHalfPi = 1.5707964f;
constexpr float kTwoPi = 6.2831855f;

// What is asked before a corner is moved (floorelevation::CanSetElevation).
constexpr uint32_t kCornerChecks = 0x2bb7;

// UNKNOWN: what this bit of a placeholder's placement flags (attribute 0xd, set at 0x7963c5) says; the placeholders
// under the first four steps have 0. No code that reads those flags tests 0x400.
constexpr uint32_t kPlaceholderPastFirstTile = 0x400;

WorldTile TileAt(const WorldPoint &position)
{
    WorldTile tile{};
    worldmath::PositionToTile(&tile.x, &position.x);
    return tile;
}

// The step from one stair to the next.
struct Step {
    float x, y;
};
Step StepOf(int32_t facing)
{
    switch (facing) {
    case 0: return {0.0f, kStepLength};
    case 2: return {-kStepLength, 0.0f};
    case 4: return {0.0f, -kStepLength};
    case 6: return {kStepLength, 0.0f};
    }
    return {0.0f, 0.0f};
}

bool MayMove(const WorldTile &corner, float elevation)
{
    return floorelevation::CanSetElevation(&corner, elevation, kCornerChecks, nullptr);
}

struct FacedCorners {
    WorldTile frontLeft, backLeft, backRight, frontRight;
};
FacedCorners FacedCornersOf(const TileCoord &tile, int32_t facing)
{
    // Round the tile from the front left one of facing 0.
    const std::array<WorldTile, 4> corners{{{tile.x, tile.y + 1, tile.level},
                                            {tile.x, tile.y, tile.level},
                                            {tile.x + 1, tile.y, tile.level},
                                            {tile.x + 1, tile.y + 1, tile.level}}};
    const int32_t first = facing / 2;
    return {corners[first], corners[(first + 1) % 4], corners[(first + 2) % 4], corners[(first + 3) % 4]};
}

TileCoord CoordOf(const WorldTile &tile) { return {tile.x, tile.y, tile.level}; }

// A flight that is being put up.
class Flight {
public:
    Flight(cITSProductModularStairs *product, bool charged, const TileQuadrant &top, const WorldPoint &end,
           cTSUserToolUndoableFloorElevation *heights, cTSUserToolUndoableModularStairs *stairs, SnapState *report);

    bool Place(bool wholeTiles);

private:
    bool CheckEnds();
    bool FindFacing();
    bool PlaceTopLanding();
    bool PlaceStep(int32_t index);
    bool PlacePlaceholders(int32_t index);
    bool PlaceBottomLanding();

    void LevelLastTile();
    bool LevelBesideStep(int32_t index);
    bool LevelCorner(const WorldTile &corner, float elevation);
    bool LevelWholeTile(const WorldTile &tile, LevelFor purpose);

    // No record: there is room.
    bool AddObject(StairPiece piece, const WorldPoint &position, int32_t facing);
    bool AddStep(StairPiece piece, const WorldPoint &position);
    bool AddPlaceholder(const WorldPoint &position, uint32_t attributeD);

    // The answer is no, because of the place. Always false.
    template <class Spot> bool Refuse(Fault fault, const Spot &place);
    bool Refuse(Fault fault, const WorldPoint &place)
    {
        return Refuse(fault, Vec3{place.x, place.y, std::bit_cast<float>(place.level)});
    }

    uint32_t GuidOf(StairPiece piece) const { return mGuids[static_cast<uint32_t>(piece)]; }
    WorldPoint Ahead(const WorldPoint &position, int32_t steps) const
    {
        const auto count = static_cast<float>(steps);
        return {position.x + count * mStep.x, position.y + count * mStep.y, position.level};
    }
    float HeightAboveGround() const
    {
        return static_cast<float>(static_cast<double>(mHeight) - worldheights::GroundHeightAt(&mPosition));
    }

    cIWorldDB *const mWorld = worldsvc::GetWorldDB();
    cTSUserToolUndoableFloorElevation *const mHeights;
    cTSUserToolUndoableModularStairs *const mStairs;
    SnapState *const mReport;

    std::array<uint32_t, kStairPieceCount> mGuids;
    int32_t mCost;

    const TileQuadrant mTop;
    const WorldTile mTopTile;
    const WorldPoint mEnd;
    const WorldTile mEndTile;
    Vec3 mTopCentre;

    int32_t mFacing = 0;
    float mLength = 0.0f; // from the middle of the top tile to the end
    Step mStep{};
    float mStepHeight = 0.0f;
    int32_t mStepCount = 0;

    // The step placed last.
    WorldPoint mPosition{};
    WorldPoint mPrevious{}; // where the one before it is
    float mHeight = 0.0f;
    float mDrop = 0.0f; // how far it is above the ground
};

Flight::Flight(cITSProductModularStairs *product, bool charged, const TileQuadrant &top, const WorldPoint &end,
               cTSUserToolUndoableFloorElevation *heights, cTSUserToolUndoableModularStairs *stairs, SnapState *report)
    : mHeights(heights), mStairs(stairs), mReport(report), mCost(charged ? static_cast<int32_t>(product->GetPrice()) : 0),
      mTop(top), mTopTile{top.x, top.y, top.level, static_cast<int8_t>(top.quadrant)}, mEnd(end), mEndTile(TileAt(end))
{
    for (uint32_t piece = 0; piece < kStairPieceCount; ++piece) {
        mGuids[piece] = product->GetObjectGuid(static_cast<StairPiece>(piece));
    }
    uint32_t &bottomStep = mGuids[static_cast<uint32_t>(StairPiece::BottomStep)];
    if (!bottomStep) bottomStep = GuidOf(StairPiece::Step);
    worldmath::TileCentreOnGround(&mTopCentre.x, &mTopTile.x);
}

template <class Spot> bool Flight::Refuse(Fault fault, const Spot &place)
{
    if (mReport) mReport->Add(SnapErrorReport(fault, ObjectPlacement::kOnGround, place));
    return false;
}

bool Flight::AddObject(StairPiece piece, const WorldPoint &position, int32_t facing)
{
    const GroundCursorPos at{position.x, position.y, position.level};
    return !mStairs || mStairs->AddObject(GuidOf(piece), &at, &facing, 0.0f, 0, false, false, 0);
}

bool Flight::AddStep(StairPiece piece, const WorldPoint &position)
{
    const GroundCursorPos at{position.x, position.y, position.level};
    return !mStairs || mStairs->AddObject(GuidOf(piece), &at, &mFacing, mHeight, mCost, true, false, 0);
}

bool Flight::AddPlaceholder(const WorldPoint &position, uint32_t attributeD)
{
    const GroundCursorPos at{position.x, position.y, position.level};
    return !mStairs ||
           mStairs->AddObject(GuidOf(StairPiece::Placeholder), &at, &mFacing, 0.0f, 0, false, true, attributeD);
}

bool Flight::CheckEnds()
{
    if (!mWorld->HasFloorOrGround(&mTopTile, kWholeTile, true)) return Refuse(kNoFloorAtTop, mTop);

    const bool sameX = mEndTile.x == mTop.x, sameY = mEndTile.y == mTop.y;
    if (sameX && sameY && mEndTile.level == mTop.level) return Refuse(kNotClearOfTop, mTop);
    if (!sameX && !sameY && mEndTile.level != 0) return Refuse(kWrongDirection, mEndTile);
    if (mEnd.level == 0 &&
        mWorld->GetTerrain()->IsAboveGround(static_cast<int32_t>(mEnd.x), static_cast<int32_t>(mEnd.y))) {
        return Refuse(kWrongDirection, mEndTile);
    }
    return true;
}

bool Flight::FindFacing()
{
    const float dx = mEnd.x - mTopCentre.x;
    const float dy = mEnd.y - mTopCentre.y;
    const float angle = static_cast<float>(std::atan2(static_cast<double>(dy), static_cast<double>(dx)));
    mFacing = (wallplacement::Round((angle - kHalfPi) / kTwoPi * 4.0f) & 3) * 2;
    if (!IsFrontQuadrant(&mTop, &mFacing)) return Refuse(kWrongDirection, mEndTile);

    mLength = static_cast<float>(std::sqrt(static_cast<double>(dy * dy + dx * dx)));
    mStep = StepOf(mFacing);
    return true;
}

// Without a record for heights an uneven tile will do.
bool Flight::LevelWholeTile(const WorldTile &tile, LevelFor purpose)
{
    if (worldstructure::IsTileFlat(&tile) || !mHeights) return true;
    const TileCoord coord = CoordOf(tile);
    return LevelTile(&coord, &mFacing, purpose, true, nullptr, mHeights);
}

bool Flight::PlaceTopLanding()
{
    if (!LevelWholeTile(mTopTile, LevelFor::Top)) return Refuse(kTopNotLevel, mTopTile);
    WorldPoint centre;
    simgeom::TileCentre(&centre.x, &mTopTile.x);
    return AddObject(StairPiece::Landing, centre, mFacing) || Refuse(kNoRoomForTopLanding, centre);
}

bool Flight::LevelCorner(const WorldTile &corner, float elevation)
{
    if (mWorld->GetElevation(&corner) == elevation) return true;
    if (!mHeights || !MayMove(corner, elevation)) return Refuse(kGroundNotLevel, TileAt(Ahead(mPrevious, 2)));
    mHeights->MoveCorner(&corner, elevation, false, 0);
    return true;
}

// The ground of the step's tile sticks out of the flight: it is brought to the slope.
bool Flight::LevelBesideStep(int32_t index)
{
    const FacedCorners corners = FacedCornersOf(CoordOf(TileAt(mPosition)), mFacing);
    const int32_t stepInTile = index % kStepsPerTile;

    const float front = mHeight - static_cast<float>(kStepsPerTile - 1 - stepInTile) * mStepHeight;
    if (!LevelCorner(corners.frontLeft, front) || !LevelCorner(corners.frontRight, front)) return false;
    if (stepInTile == 0) return true;
    const float back = static_cast<float>(stepInTile) * mStepHeight + mHeight;
    return LevelCorner(corners.backLeft, back) && LevelCorner(corners.backRight, back);
}

// The tile after the last step goes to its height, as far as it may.
void Flight::LevelLastTile()
{
    if (!mHeights) return;
    for (const WorldTile &corner : worldmath::CornersOf(TileAt(Ahead(mPosition, 1)))) {
        if (MayMove(corner, mHeight)) mHeights->MoveCorner(&corner, mHeight, false, 0);
    }
}

bool Flight::PlaceStep(int32_t index)
{
    mHeight -= mStepHeight;
    mPosition = Ahead(mPosition, 1);
    mDrop = mHeight - static_cast<float>(worldheights::GroundHeightAt(&mPosition));
    if (mDrop + kDeckTolerance < kDeckHeight) {
        TileQuadrant quadrant;
        worldmath::PositionToTileQuadrant(&quadrant, &mPosition.x);
        if (worldheights::IsDeckFoundationKind4Tile(&quadrant)) return Refuse(kNotClearOfTop, mPosition);
    }

    WorldPoint left, right;
    StepEnds(&mPosition, &mFacing, &left, &right);
    const auto isUnderGround = [this](const WorldPoint &end) {
        return mHeight - static_cast<float>(worldheights::GroundHeightAt(&end)) < -kGroundTolerance;
    };
    if (index + 1 == mStepCount) {
        LevelLastTile();
        mDrop = HeightAboveGround();
    } else if (isUnderGround(left) || isUnderGround(right)) {
        if (!LevelBesideStep(index)) return false;
    }

    if (index == 0) {
        const WorldPoint position{mPosition.x, mPosition.y, mTop.level};
        if (!AddStep(StairPiece::TopStep, position)) return Refuse(kNoRoomForTopStep, position);
    } else {
        const StairPiece piece = index < mStepCount - 1 ? StairPiece::Step : StairPiece::BottomStep;
        if (!AddStep(piece, mPosition)) return Refuse(kNoRoomForStep, mPosition);
    }
    if (!PlacePlaceholders(index)) return false;
    mPrevious = mPosition;
    return true;
}

// One in the middle of each tile the flight crosses, on every level it passes (the end's own has none).
bool Flight::PlacePlaceholders(int32_t index)
{
    if (mEnd.level == mTop.level || index % kStepsPerTile != kStepsPerTile / 2) return true;
    const uint32_t attribute = index / kStepsPerTile > 0 ? kPlaceholderPastFirstTile : 0;
    const int32_t lowest = mTop.level < mEnd.level ? mTop.level : mEnd.level + 1;
    const int32_t highest = mTop.level > mEnd.level ? mTop.level : mEnd.level - 1;
    for (int32_t level = lowest; level <= highest; ++level) {
        const WorldPoint position{mPosition.x, mPosition.y, level};
        if (!AddPlaceholder(position, attribute)) return Refuse(kNoRoomUnderFlight, position);
    }
    return true;
}

bool Flight::PlaceBottomLanding()
{
    int32_t endVertex[3];
    worldmath::RoundPositionToTileB(endVertex, &mEnd.x);
    if (worldheights::VertexTouchesDeckFoundation(endVertex)) mDrop -= kDeckHeight;

    const WorldPoint landing = Ahead(mPrevious, 2);
    const WorldTile tile = TileAt(landing);
    if (!mWorld->HasFloorOrGround(&tile, kWholeTile, true)) return Refuse(kNoFloorAtBottom, tile);
    if (worldheights::IsSunkenTile(&tile.x)) return Refuse(kNoFloorAtBottom, tile);
    if (mDrop > kGroundTolerance) return Refuse(kEndsInTheAir, landing);

    const WorldPoint start = Ahead({mTopCentre.x, mTopCentre.y, mTop.level}, 2);
    if (IsWallInTheWay(&start, &mPrevious)) return Refuse(kWallInTheWay, landing);
    if (!LevelWholeTile(tile, LevelFor::Bottom)) return Refuse(kGroundNotLevel, tile);
    return AddObject(StairPiece::Landing, landing, (mFacing + 4) % 8) || Refuse(kWrongDirection, landing);
}

bool Flight::Place(bool wholeTiles)
{
    if (!CheckEnds() || !FindFacing()) return false;

    mStepCount = static_cast<int32_t>(std::ceil((mLength - kHalfTile) * static_cast<float>(kStepsPerTile)));
    if (wholeTiles) mStepCount = (mStepCount + kStepsPerTile - 1) / kStepsPerTile * kStepsPerTile;
    mStepHeight = mWorld->GetLevelHeight();
    if (!PlaceTopLanding()) return false;

    // The edge of the top tile.
    mPosition = Ahead({mTopCentre.x, mTopCentre.y, mTop.level}, 2);
    const float deckHeight = worldlot::AnyQuadrantIsDeckFoundationKind4(&mTop) ? kDeckHeight : 0.0f;
    mHeight = static_cast<float>(worldheights::GroundHeightAt(&mPosition) + static_cast<double>(deckHeight));
    mPosition.level = mEnd.level;
    mPrevious = mPosition;
    for (int32_t index = 0; index < mStepCount; ++index) {
        if (!PlaceStep(index)) return false;
    }
    return PlaceBottomLanding();
}

} // namespace

// 0x795875
bool __cdecl PlaceFlight(uint32_t stairsId, const TileQuadrant *top, bool wholeTiles, bool charged, const WorldPoint *end,
                         cTSUserToolUndoableFloorElevation *heights, cTSUserToolUndoableModularStairs *stairs,
                         SnapState *report)
{
    const cRZAutoRefCount<cITSProductModularStairs> product(
        static_cast<cITSProductModularStairs *>(TSGlobals()->GetCatalog()->FindStairs(stairsId)));
    return Flight(product.Get(), charged, *top, *end, heights, stairs, report).Place(wholeTiles);
}

// 0x795539
bool __cdecl LevelTile(const TileCoord *tile, const int32_t *facing, LevelFor purpose, bool apply, float *elevation,
                       cTSUserToolUndoableFloorElevation *heights)
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    const FacedCorners corners = FacedCornersOf(*tile, *facing);
    std::array<WorldTile, 3> toMove;
    int32_t count = 0;
    float height;

    if (purpose == LevelFor::Top) {
        toMove = {corners.backLeft, corners.backRight, {}};
        count = 3;
        const float left = world->GetElevation(&corners.frontLeft);
        const float right = world->GetElevation(&corners.frontRight);
        const bool leftHigher = left > right;
        toMove[2] = leftHigher ? corners.frontRight : corners.frontLeft;
        height = leftHigher ? left : right;
        if (!MayMove(toMove[2], height)) {
            toMove[2] = leftHigher ? corners.frontLeft : corners.frontRight;
            height = leftHigher ? right : left;
        }
    } else {
        toMove = {corners.frontLeft, corners.frontRight, {}};
        count = 2;
        const float left = world->GetElevation(&corners.backLeft);
        const float right = world->GetElevation(&corners.backRight);
        const bool rightHigher = right > left;
        height = std::min(left, right);
        if (purpose == LevelFor::LowerBack) {
            count = 3;
            toMove[2] = rightHigher ? corners.backRight : corners.backLeft;
            if (!MayMove(toMove[2], height)) {
                toMove[2] = rightHigher ? corners.backLeft : corners.backRight;
                height = std::max(left, right);
            }
        } else if (!MayMove(corners.frontLeft, height) || !MayMove(corners.frontRight, height)) {
            height = std::max(left, right);
        }
    }

    for (int32_t i = 0; i < count; ++i) {
        if (!MayMove(toMove[i], height)) return false;
        if (apply) heights->MoveCorner(&toMove[i], height, false, 0);
    }
    if (elevation) *elevation = height;
    return true;
}

// 0x79765f
bool __cdecl IsWallInTheWay(const WorldPoint *from, const WorldPoint *to)
{
    if (from->level == to->level && nGZCompGeom::NearlyEqual(from->x, to->x) &&
        nGZCompGeom::NearlyEqual(from->y, to->y)) {
        return false;
    }
    struct Point {
        float x, y;
    };
    const float dx = to->x - from->x;
    const float dy = to->y - from->y;
    const float perLength = 1.0f / static_cast<float>(std::sqrt(static_cast<double>(dy * dy + dx * dx)));
    const Point step{dx * perLength * kStepLength, dy * perLength * kStepLength};
    const auto [lowest, highest] = std::minmax(from->level, to->level);

    cIPartitionManager *const partitions = worldsvc::GetWorldDB()->GetPartitions();
    const auto count = static_cast<int32_t>(partitions->SegmentCount() - partitions->FenceCount());
    for (int32_t index = 0; index < count; ++index) {
        const WallSegment wall = partitions->GetSegment(static_cast<uint32_t>(index));
        const int32_t level = wall.from.level;
        if (level < lowest || level > highest) continue;

        Point start{from->x, from->y}, end{to->x, to->y};
        if (level == from->level) start = {start.x - step.x, start.y - step.y};
        if (level == to->level) end = {step.x + end.x, step.y + end.y};
        const Point direction{end.x - start.x, end.y - start.y};
        if (worldmath::SegmentCrossesPath(&wall.from.x, &start.x, &end.x, &direction.x)) return true;
    }
    return false;
}

// 0x7950e6
bool __cdecl IsFrontQuadrant(const TileQuadrant *quadrant, const int32_t *facing)
{
    switch (*facing) {
    case 0: return (quadrant->quadrant & 2) != 0;
    case 2: return (quadrant->quadrant & 1) != 0;
    case 4: return (quadrant->quadrant & 8) != 0;
    case 6: return (quadrant->quadrant & 4) != 0;
    }
    return false;
}

// 0x79511f
void __cdecl CornersFromFront(const TileCoord *tile, const int32_t *facing, TileCoord *frontLeft, TileCoord *backLeft,
                              TileCoord *backRight, TileCoord *frontRight)
{
    const FacedCorners corners = FacedCornersOf(*tile, *facing);
    *frontLeft = CoordOf(corners.frontLeft);
    *backLeft = CoordOf(corners.backLeft);
    *backRight = CoordOf(corners.backRight);
    *frontRight = CoordOf(corners.frontRight);
}

// 0x795239
void __cdecl StepEnds(const WorldPoint *centre, const int32_t *facing, WorldPoint *left, WorldPoint *right)
{
    *left = *right = *centre;
    switch (*facing) {
    case 0:
    case 4:
        left->x -= kHalfTile;
        right->x += kHalfTile;
        break;
    case 2:
    case 6:
        left->y -= kHalfTile;
        right->y += kHalfTile;
        break;
    }
}

} // namespace stairsplacement
