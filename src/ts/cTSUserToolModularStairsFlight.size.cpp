// Where a flight of modular stairs reaches the ground (src/ts/cTSUserToolModularStairsFlight.h). Built for size, as the
// original is.
#include "ts/cTSUserToolModularStairsFlight.h"

#include "gz/cRZAutoRefCount.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters2.h"   // GetCachedSingletonC
#include "simantics/SimGeometry.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSProductBuildStructures.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSSimSystem.h"
#include "ts/cTSUserToolUndoableFloorElevation.h"
#include "world/FloorElevationRules.h"
#include "world/ObjectPlacementRules.h"
#include "world/WallPlacementShapes.h" // Round
#include "world/WorldHeights.h"
#include "world/WorldLotQueries.h"
#include "world/WorldService.h"
#include "world/WorldStructureQueries.h"
#include "world/cPartitionManager.h"

#include <algorithm>
#include <bit>

using nTSWorld::cIWorldDB;
using nTSWorld::LayerVertex;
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
constexpr float kTolerance = 0.001f;
constexpr uint32_t kCornerChecks = 0x2bb7; // what is asked before a corner is moved (floorelevation::Check)

// The world's own faults, which other tools have too.
constexpr int32_t kAboveGround = 0x1d; // a corner of the tile hangs over the ground
constexpr int32_t kInWater = 0x1c;     // or the tile is sunken into a deck

WorldTile TileOf(const TileCoord &tile) { return {tile.x, tile.y, tile.level}; }

LayerVertex VertexOf(const TileCoord &corner)
{
    LayerVertex vertex;
    worldmath::TileToFloats(&vertex.x, &corner.x);
    return vertex;
}

WorldPoint CentreOf(const TileCoord &tile)
{
    WorldPoint centre;
    simgeom::TileCentre(&centre.x, &tile.x);
    return centre;
}

bool MayMove(const TileCoord &corner, float elevation)
{
    const WorldTile tile = TileOf(corner);
    return floorelevation::CanSetElevation(&tile, elevation, kCornerChecks, nullptr);
}

float DeckHeightAt(const TileCoord &corner)
{
    return worldheights::VertexTouchesDeckFoundation(&corner.x) ? kDeckHeight : 0.0f;
}

// The flight that is let run down from its top tile.
class Descent {
public:
    Descent(cITSProductModularStairs *product, const TileQuadrant &top, cTSUserToolUndoableFloorElevation *heights,
            SnapState *report)
        : mStepGuid(product->GetObjectGuid(StairPiece::Step)),
          mLandingGuid(product->GetObjectGuid(StairPiece::Landing)), mTop{top.x, top.y, top.level},
          mTopQuadrant(top), mHeights(heights), mReport(report)
    {
    }

    bool Find(WorldPoint *end);

private:
    // What the flight finds on a tile it comes to.
    enum class Tile {
        kPassed,  // no ground to end on: it goes on to the next tile
        kBlocked, // it cannot be here; it may be able to on the level below
        kLands,
        kRefused, // the flight is impossible, and the report says why
    };

    void FindDirection();
    bool LeaveTop();
    Tile TryTile(const TileCoord &tile);
    Tile TryGround(const TileCoord &tile);
    bool PlaceEnd(const TileCoord &tile, WorldPoint *end);

    float HeightOf(const TileCoord &corner, float deckHeight) const
    {
        const WorldTile tile = TileOf(corner);
        return mWorld->GetElevation(&tile) + deckHeight;
    }
    bool IsInside(const TileCoord &coord) const
    {
        const WorldTile tile = TileOf(coord);
        return mWorld->IsInside(&tile);
    }
    bool HasFloorOrGround(const TileCoord &coord) const
    {
        const WorldTile tile = TileOf(coord);
        return mWorld->HasFloorOrGround(&tile, kWholeTile, true);
    }

    // The answer is no, because of the tile. Always false.
    bool Refuse(int32_t fault, const TileCoord &tile)
    {
        if (mReport) mReport->Add(SnapErrorReport(fault, ObjectPlacement::kOnGround, TileOf(tile)));
        return false;
    }
    // Why the flight ends nowhere, if it does not on another level either.
    void Note(int32_t fault, const TileCoord &tile)
    {
        mFault = fault;
        const WorldPoint centre = CentreOf(tile);
        mFaultPlace = {centre.x, centre.y, std::bit_cast<float>(centre.level)};
    }
    void NoteFirst(int32_t fault, const TileCoord &tile)
    {
        if (mFault == 0) Note(fault, tile);
    }

    cIWorldDB *const mWorld = worldsvc::GetWorldDB();
    const uint32_t mStepGuid, mLandingGuid;
    const TileCoord mTop;
    const TileQuadrant mTopQuadrant;
    cTSUserToolUndoableFloorElevation *const mHeights;
    SnapState *const mReport;

    int32_t mX = 0, mY = 0; // a tile further down
    int32_t mFacing = 0;
    TileCoord mFirst{}; // the one after the top
    float mStepHeight = 0.0f;
    float mTopHeight = 0.0f;
    bool mTopOnDeck = false;

    // Of the tile the flight is on.
    float mBack = 0.0f, mFront = 0.0f; // the flight's heights where it comes onto the tile and leaves it
    float mBackLeft = 0.0f, mBackRight = 0.0f; // the ground's at the back corners
    float mGround = 0.0f;                      // and in front
    // The flight has gone past ground it could have ended on, had that been level. What comes after counts as reached.
    // UNKNOWN: whether it is meant to stay set for the levels below: 0x796de8 clears it once, 0x7971d8 sets it.
    bool mPassedGround = false;

    int32_t mFault = 0;
    Vec3 mFaultPlace{-1.0f, -1.0f, 0.0f};
};

void Descent::FindDirection()
{
    switch (mTopQuadrant.quadrant) {
    case 1:
        mX = -1;
        mFacing = 2;
        break;
    case 2:
        mY = 1;
        mFacing = 0;
        break;
    case 4:
        mX = 1;
        mFacing = 6;
        break;
    case 8:
        mY = -1;
        mFacing = 4;
        break;
    }
}

// The flight may begin at the top tile and go on to the next.
bool Descent::LeaveTop()
{
    if (!HasFloorOrGround(mTop)) return Refuse(kNoFloorAtTop, mTop);
    const WorldTile top = TileOf(mTop);
    if (worldheights::AnyCornerAboveGround(&top)) return Refuse(kAboveGround, mTop);

    FindDirection();
    if (worldstructure::IsTileFlat(&top)) {
        const WorldPoint centre = CentreOf(mTop);
        mTopHeight = static_cast<float>(worldheights::GroundHeightAt(&centre));
    } else if (!LevelTile(&mTop, &mFacing, LevelFor::Top, false, &mTopHeight, mHeights)) {
        return Refuse(kTopNotLevel, mTop);
    }
    mTopOnDeck = worldlot::AnyQuadrantIsDeckFoundationKind4(&mTopQuadrant);
    if (mTopOnDeck) mTopHeight += kDeckHeight;

    if (IsPieceBlocked(mLandingGuid, &mTop, &mFacing)) return Refuse(kNoRoomForTopLanding, mTop);
    if (IsWallInFront(&mTop, &mFacing)) return Refuse(kWallInTheWay, mTop);

    mStepHeight = mWorld->GetLevelHeight();
    worldmath::NeighbourTile(&mFirst.x, &mTop.x, mTopQuadrant.quadrant);
    if (!IsInside(mFirst)) return Refuse(kNoRoomForStep, mFirst);
    return true;
}

Descent::Tile Descent::TryTile(const TileCoord &tile)
{
    const WorldTile world = TileOf(tile);
    if (worldheights::AnyCornerAboveGround(&world)) {
        Note(kAboveGround, tile);
        return Tile::kBlocked;
    }
    if (worldheights::IsSunkenTile(&tile.x)) {
        Note(kInWater, tile);
        return Tile::kBlocked;
    }
    if (IsPieceBlocked(mStepGuid, &tile, &mFacing)) {
        Note(kWrongDirection, tile);
        return Tile::kBlocked;
    }
    // The original asks the same once more, for another fault. An object does not come or go between.
    if (IsPieceBlocked(mStepGuid, &tile, &mFacing)) {
        Note(kNoRoomForStep, tile);
        return Tile::kBlocked;
    }
    if (HasFloorOrGround(tile)) {
        const Tile found = TryGround(tile);
        if (found != Tile::kPassed) return found;
    }
    NoteFirst(kEndsInTheAir, tile);
    return Tile::kPassed;
}

// Whether the flight ends on the tile's ground.
Descent::Tile Descent::TryGround(const TileCoord &tile)
{
    TileCoord frontLeft, backLeft, backRight, frontRight;
    CornersFromFront(&tile, &mFacing, &frontLeft, &backLeft, &backRight, &frontRight);
    if (mPassedGround) {
        mBackLeft = mBackRight = mBack;
    } else {
        // ORIGINAL-BUG: 0x796f18 asks about the deck at the left corner for the right one too.
        const float deck = DeckHeightAt(backLeft);
        mBackLeft = HeightOf(backLeft, deck);
        mBackRight = HeightOf(backRight, deck);
    }

    const float leftDeck = DeckHeightAt(frontLeft);
    const float rightDeck = DeckHeightAt(frontRight);
    const float left = HeightOf(frontLeft, leftDeck);
    const float right = HeightOf(frontRight, rightDeck);
    // The higher corner, or the lower when the higher can be brought down to the flight.
    if (right > left) {
        mGround = rightDeck == 0.0f && MayMove(frontRight, mFront) ? left : right;
    } else {
        mGround = leftDeck == 0.0f && MayMove(frontLeft, mFront) ? right : left;
    }

    const bool comesOnto = mBack + kTolerance > mBackLeft || mBack + kTolerance > mBackRight;
    if (!comesOnto || !(mGround > mFront - kTolerance)) return Tile::kPassed;

    const bool isFirst = tile.x == mFirst.x && tile.y == mFirst.y && tile.level == mFirst.level;
    if (isFirst) {
        // It has to go on: the ground must make way.
        if (!MayMove(frontLeft, mFront) || !MayMove(frontRight, mFront)) {
            Refuse(kNotClearOfTop, tile);
            return Tile::kRefused;
        }
    } else {
        const WorldTile world = TileOf(tile);
        if (worldstructure::IsTileFlat(&world) ||
            LevelTile(&tile, &mFacing, LevelFor::Unidentified1, false, nullptr, mHeights)) {
            return Tile::kLands;
        }
        if (!MayMove(frontLeft, mFront) || !MayMove(frontRight, mFront)) {
            NoteFirst(kGroundNotLevel, tile);
            return Tile::kBlocked;
        }
    }
    mPassedGround = true;
    return Tile::kPassed;
}

// The flight ends on the tile; there must be room for its bottom landing.
bool Descent::PlaceEnd(const TileCoord &tile, WorldPoint *end)
{
    const int32_t steps = std::min(kStepsPerTile, wallplacement::Round((mGround - mFront) / mStepHeight));
    const auto x = static_cast<float>(mX);
    const auto y = static_cast<float>(mY);
    WorldPoint place = CentreOf(tile);
    place.x += x * kHalfTile;
    place.y += y * kHalfTile;
    // The steps that would be in the ground are left out, unless the ground falls away in front.
    if (!(std::min(mBackLeft, mBackRight) > mGround + kTolerance)) {
        const float length = static_cast<float>(steps) * kStepLength;
        place.x -= length * x;
        place.y -= length * y;
    }

    const WorldPoint onLanding{place.x + x * kHalfTile, place.y + y * kHalfTile, tile.level};
    TileCoord landing;
    worldmath::PositionToTile(&landing.x, &onLanding.x);
    if (!IsInside(landing)) return Refuse(kWrongDirection, landing);
    const WorldTile world = TileOf(landing);
    if (worldheights::AnyCornerAboveGround(&world)) return Refuse(kAboveGround, landing);
    if (worldheights::IsSunkenTile(&landing.x)) return Refuse(kInWater, landing);
    if (!LevelTile(&landing, &mFacing, LevelFor::Bottom, false, nullptr, mHeights)) {
        return Refuse(kWrongDirection, landing);
    }
    if (IsPieceBlocked(mLandingGuid, &landing, &mFacing)) return Refuse(kWrongDirection, landing);
    // UNKNOWN: why the report is left empty then (0x79755b, 0x79756b).
    if (mTopOnDeck && mFault == kWrongDirection) return false;

    if (end) *end = place;
    return true;
}

bool Descent::Find(WorldPoint *end)
{
    if (!LeaveTop()) return false;

    const int32_t lowest = mWorld->GetMinLevel();
    for (int32_t level = mFirst.level; level >= lowest; --level) {
        TileCoord tile{mFirst.x, mFirst.y, level};
        mBack = mTopHeight;
        while (IsInside(tile)) {
            mFront = mBack - mStepHeight * kStepsPerTile;
            const Tile found = TryTile(tile);
            if (found == Tile::kLands) return PlaceEnd(tile, end);
            if (found == Tile::kRefused) return false;
            if (found == Tile::kBlocked) break;
            tile.x += mX;
            tile.y += mY;
            mBack = mFront;
        }
    }
    // No tile was looked at: the caller finds out itself.
    if (mFault == 0) return true;
    if (mReport) mReport->Add(SnapErrorReport(mFault, ObjectPlacement::kOnGround, mFaultPlace));
    return false;
}

} // namespace

// 0x7969ea
bool __cdecl PlaceFlightToGround(uint32_t stairsId, const TileQuadrant *top, bool charged, WorldPoint *end,
                                 cTSUserToolUndoableFloorElevation *heights, cTSUserToolUndoableModularStairs *stairs,
                                 SnapState *report)
{
    WorldPoint unwanted{-1.0f, -1.0f, 0};
    WorldPoint *const place = end ? end : &unwanted;
    if (!FindFlightEnd(stairsId, *top, place, heights, report)) return false;
    heights->Commit();
    return PlaceFlight(stairsId, top, false, charged, place, heights, stairs, report);
}

// 0x796a7c
bool __cdecl FindFlightEnd(uint32_t stairsId, TileQuadrant top, WorldPoint *end,
                           cTSUserToolUndoableFloorElevation *heights, SnapState *report)
{
    const cRZAutoRefCount<cITSProductModularStairs> product(
        static_cast<cITSProductModularStairs *>(TSGlobals()->GetCatalog()->FindStairs(stairsId)));
    return Descent(product.Get(), top, heights, report).Find(end);
}

// 0x7952ba
bool __cdecl IsPieceBlocked(uint32_t guid, const TileCoord *tile, const int32_t *facing)
{
    const WorldPoint centre = CentreOf(*tile);
    cITSGlobals *const globals = TSGlobals();
    void *const definition = globals->GetObjectDefTable()->FindRecord(guid);
    if (!definition) return false;

    ifaces::GscObjectTable *const objects = globals->GetObjectTable();
    auto *const simSystem = static_cast<cITSSimSystem *>(GetCachedSingletonC());
    if (simSystem) simSystem->PushB0();
    const int16_t id = objects->CreateObject(definition, 0, 0, 0);
    uint16_t madeId;
    bool blocked;
    {
        const cRZAutoRefCount<ifaces::cTSObject> object(static_cast<ifaces::cTSObject *>(objects->FindObject(id)));
        blocked = IsTooNearNeighbours(object.Get(), &centre.x, facing, 0.0f, 0.0f);
        madeId = object->GetObjectId();
    }
    objects->DeleteObject(madeId);
    if (simSystem) simSystem->PopB0();
    return blocked;
}

// 0x7953b5
bool __cdecl IsWallInFront(const TileCoord *tile, const int32_t *facing)
{
    TileCoord frontLeft, backLeft, backRight, frontRight;
    CornersFromFront(tile, facing, &frontLeft, &backLeft, &backRight, &frontRight);
    const WallSegment walls[] = {
        {VertexOf(frontLeft), VertexOf(frontRight)},
        {VertexOf(backLeft), VertexOf(frontRight)},
        {VertexOf(backRight), VertexOf(frontLeft)},
    };
    nTSWorld::cIPartitionManager *const partitions = worldsvc::GetWorldDB()->GetPartitions();
    return std::ranges::any_of(walls, [&](const WallSegment &wall) { return partitions->HasWallSegment(&wall); });
}

// 0x7e9ab0
bool __cdecl IsTooNearNeighbours(ifaces::cTSObject *piece, const float *position, const int32_t *facing, float height,
                                 float margin)
{
    return !ObjectPlacement::ValidateNeighbours(piece, position, facing, height, margin, 0, nullptr);
}

} // namespace stairsplacement
