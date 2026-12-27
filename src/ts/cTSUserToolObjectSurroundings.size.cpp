// What cTSUserToolObject (src/ts/cTSUserToolObject.h) does to the floors, the ground and the walls round an object. All of
// it goes through undo records of the tool's. Built for size, as the original is.
#include "ts/cTSUserToolObject.h"

#include "compgeom/CompGeom.h"
#include "ifaces/cTSObject.h"
#include "ts/ObjectParts.h"
#include "ts/ObjectToolQueries.h"
#include "ts/PirateShipParts.h"
#include "ts/UndoRecords.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cTSObjectFootprint.h"
#include "world/FloorElevationRules.h"
#include "world/FloorLayingRules.h"
#include "world/TileCorners.h"
#include "world/WorldHeights.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/cPartitionManager.h"

#include <algorithm>
#include <climits>
#include <cmath>

using Object = ifaces::cTSObject;
using nTSWorld::cIPartitionManager;
using nTSWorld::cIWorldDB;
using nTSWorld::LayerVertex;
using nTSWorld::WorldPoint;
using nTSWorld::WorldTile;
using objectparts::PartRef;

namespace {

constexpr int8_t kWholeTile = 0xf;
constexpr int kLastQuarter = 8; // the quarters of a tile are the bits 1, 2, 4 and 8
constexpr float kHeightTolerance = 0.001f;
constexpr int32_t kStairsKind = 0xa; // 0x68271c treats stairs as architectural supports (kind 5)

// What is asked before a corner is moved (floorelevation::CanSetElevation).
constexpr uint32_t kGroundChecks = 0x3bf7;
constexpr uint32_t kCeilingChecks = 0x2bb7;

WorldTile TileAt(const GroundCursorPos &position)
{
    WorldTile tile{};
    worldmath::PositionToTile(&tile.x, &position.x);
    tile.segments = kWholeTile;
    return tile;
}

int32_t Floor(float value) { return static_cast<int32_t>(std::floor(value)); }
int32_t Ceiling(float value) { return static_cast<int32_t>(std::ceil(value)); }

// Where a part of a multi-tile object is, in tiles.
struct PartTile {
    int32_t x, y, level;
};
PartTile TileOf(ifaces::ObjectTrackerHost *part)
{
    PartTile tile;
    part->GetTilePosition(&tile.y, &tile.x, &tile.level);
    return tile;
}

} // namespace

// ---- floors ----

// 0x67a8a7
void cTSUserToolObject::SetFloorPattern(const WorldTile *quarter, const nTSWorld::WorldName *pattern, bool onFloor)
{
    if (onFloor) {
        mFloorUndoable->LayFloor(quarter, pattern);
    } else {
        mFloorUndoable->ReplaceBothSides(quarter, pattern);
    }
}

// 0x67fab0
bool cTSUserToolObject::FitFloor(Object *object, const WorldTile *quarter)
{
    bool changed = false;
    if (object->IsAttribute8Bit12Set() && mWorldDB->HasFloor(quarter, quarter->segments, true) &&
        floorrules::CanTakeFloor(quarter, nullptr, nullptr)) {
        SetFloorPattern(quarter, &mEmptyPattern, false);
        changed = true;
    }
    if (object->IsAttribute8Bit13Set() && !mWorldDB->HasFloorOrGround(quarter, quarter->segments, true) &&
        floorrules::CanLayFloor(quarter, nullptr, this, true)) {
        SetFloorPattern(quarter, &mDefaultPattern, true);
        changed = true;
    }
    return changed;
}

// 0x67a5b9
void cTSUserToolObject::SetFloorBetween(float height, GroundCursorPos from, GroundCursorPos to, int32_t level,
                                        const nTSWorld::WorldName *pattern, bool onFloor)
{
    const auto [lowX, highX] = std::minmax(from.x, to.x);
    const auto [lowY, highY] = std::minmax(from.y, to.y);
    if (onFloor) {
        UserToolBuyBuildHelpers::EnsureLevel(this, level);
        cIWorldDB *const world = worldsvc::GetWorldDB();
        for (int32_t x = Floor(lowX); x <= Ceiling(highX); ++x) {
            for (int32_t y = Floor(lowY); y <= Ceiling(highY); ++y) {
                const WorldTile corner{x, y, level};
                if (nGZCompGeom::NearlyEqual(world->GetElevation(&corner), height)) continue;
                mHeightUndoable->SetCorner(&corner, height, 0);
            }
        }
    }
    for (int32_t x = Floor(lowX); x <= Floor(highX); ++x) {
        for (int32_t y = Floor(lowY); y <= Floor(highY); ++y) {
            for (int quarter = 1; quarter <= kLastQuarter; quarter *= 2) {
                const WorldTile tile{x, y, level, static_cast<int8_t>(quarter)};
                SetFloorPattern(&tile, pattern, onFloor);
            }
        }
    }
}

// 0x67e132
void cTSUserToolObject::PickUpStairsAndLandings(const GroundCursorPos *)
{
    Object *const object = ActiveObject();
    if (!object) return;

    for (const uint32_t part : {pirateship::kUpperFlight.top, pirateship::kLowerFlight.top}) {
        if (!PickUpStairsAt(PartPosition(object, part))) continue;
        UserToolBuyBuildHelpers::AddPreChild(mUndoable.Get(), mStairsUndoable.Get());
        undorecords::Renew(mStairsUndoable, mUndoManager);
    }
    PickUpStairsAt(PartPosition(object, pirateship::kLandingFlight.top)); // chained below, with the floors

    const auto clear = [this, object](const pirateship::Deck &deck) {
        const GroundCursorPos first = PartPosition(object, deck.first);
        const GroundCursorPos last = PartPosition(object, deck.last);
        if (!IsFound(first) || !IsFound(last)) return;
        if (deck.IsOnePart()) {
            const WorldTile tile = TileAt(first);
            worldsvc::GetWorldDB()->SetFloorVisibility(true, &tile);
        }
        SetFloorBetween(0.0f, first, last, last.level, &mEmptyPattern, false);
    };
    for (const pirateship::Deck &deck : pirateship::kLowerDecks) clear(deck);
    clear(pirateship::kLastUpperDeck);
    for (const pirateship::Deck &deck : pirateship::kUpperDecks) clear(deck);

    UserToolBuyBuildHelpers::AddPostChild(mStairsUndoable.Get(), mFloorUndoable.Get());
    UserToolBuyBuildHelpers::AddPreChild(mUndoable.Get(), mStairsUndoable.Get());
    undorecords::Renew(mFloorUndoable, mUndoManager);
    undorecords::Renew(mStairsUndoable, mUndoManager);
}

// ---- heights ----

// 0x67a1c1
void cTSUserToolObject::LowerGroundUnderDeck(int32_t minX, int32_t minY, int32_t maxX, int32_t maxY, int32_t level)
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    if (!world || !mHeightUndoable) return;

    const WorldTile middle{(minX + maxX) >> 1, (minY + maxY) >> 1, level};
    const WorldTile ground{middle.x, middle.y, 0, kWholeTile};
    if (!world->IsInside(&middle)) return;
    if (!worldheights::TileHasDeckKind1(&ground) && !worldheights::TileHasDeckKind2(&ground)) return;

    const float needed = world->GetLevelHeight() + world->GetFoundationHeight();
    for (int32_t x = ground.x; x <= ground.x + 1; ++x) {
        for (int32_t y = ground.y; y <= ground.y + 1; ++y) {
            const WorldTile corner{x, y, ground.level};
            const WorldTile above = worldmath::Above(corner);
            const float ceiling = world->GetElevation(&above);
            if (needed > ceiling - world->GetElevation(&corner) + kHeightTolerance) {
                mHeightUndoable->MoveLevels(&corner, ceiling - needed, false, 0);
            }
        }
    }
}

// 0x681429
bool cTSUserToolObject::FlattenGround(Object *object, const WorldTile *tile)
{
    if (!object) return false;
    bool moved = false;
    for (const WorldTile &corner : worldmath::CornersOf(*tile)) {
        if (!mWorldDB->IsInsideCorners(&corner) || mWorldDB->GetByteTile(tile)) continue;
        if (!floorelevation::CanSetElevation(&corner, 0.0f, kGroundChecks, nullptr)) continue;
        mHeightUndoable->MoveCorner(&corner, 0.0f, true, 0);
        moved = true;
    }
    return moved;
}

// 0x68271c
bool cTSUserToolObject::RaiseCeiling(Object *object, const WorldTile *tile)
{
    if (!object) return false;
    const bool wallTall = (object->IsKind5Object() && !object->HasPostTransform()) || object->ObjectKind() == kStairsKind;
    if (!wallTall) return false;

    bool moved = false;
    const float wallHeight = mWorldDB->GetWallHeight();
    for (const WorldTile &corner : worldmath::CornersOf(*tile)) {
        const WorldTile above = worldmath::Above(corner);
        if (!mWorldDB->IsInsideCorners(&corner) || !mWorldDB->IsInsideCorners(&above)) continue;
        const float floor = mWorldDB->GetElevation(&corner);
        const float room = mWorldDB->GetElevation(&above) - floor;
        if (wallHeight <= room + kHeightTolerance) continue;
        if (!floorelevation::CanSetElevation(&above, floor + wallHeight, kCeilingChecks, nullptr)) continue;
        mHeightUndoable->MoveLevels(&above, floor + wallHeight, true, 0);
        moved = true;
    }
    return moved;
}

// ---- walls ----

// 0x681c92
void cTSUserToolObject::PlaceEndPosts()
{
    Object *const object = ActiveObject();
    if (!objecttool::HasDefinitionFlag45Bit3(object)) return;

    worldobjects::FootprintSegmentSet segments;
    worldobjects::CollectFootprintSegments(object, &segments);
    WorldPoint position;
    object->GetDefinitionKey(&position);
    const int32_t facing = object->GetFacingNotch();
    WorldPoint first{-1.0f, -1.0f, 0}, last{-1.0f, -1.0f, 0};
    if (!objecttool::SegmentBounds(&segments, &position.x, &facing, &first, &last)) return;

    cIPartitionManager *const partitions = worldsvc::GetWorldDB()->GetPartitions();
    for (const WorldPoint &end : {first, last}) {
        const LayerVertex vertex{end.x, end.y, end.level};
        if (partitions->HasPost(&vertex)) continue;
        const uint32_t post = partitions->BestPostFor(&vertex);
        if (post) mWallUndoable->PlacePost(&vertex, &post);
    }
}

// ---- all of it ----

// 0x682390
void cTSUserToolObject::FitSurroundings(const GroundCursorPos *position, const int32_t *facing)
{
    if (!HasActivePlacement() || !mFloorUndoable || !mHeightUndoable) return;

    cIPartitionManager *const partitions = mWorldDB->GetPartitions();
    const auto fitFloors = [this, partitions](Object *part, WorldTile tile) {
        const worlditer::TileCoord cell{tile.x, tile.y, tile.level};
        if (!partitions->WallOnDiagonal(&cell)) {
            FitFloor(part, &tile);
            return;
        }
        // The two sides of the wall may have different floors.
        for (int quarter = 1; quarter <= kLastQuarter; quarter *= 2) {
            tile.segments = static_cast<int8_t>(quarter);
            FitFloor(part, &tile);
        }
    };

    Object *const object = ActiveObject();
    const WorldTile base = TileAt(*position);
    PartRef tracker;
    if (!object->QueryInterface(objectparts::kTrackerIid, tracker.AsPPVoid())) {
        fitFloors(object, base);
        RaiseCeiling(object, &base);
        return;
    }

    const bool goesUnderDecks = objecttool::IsPlacementType3DNotifyingWorld(object);
    const bool flattensGround = object->IsAttribute28Bit11Set();
    const int32_t turn = FacingPointerToNotch(facing);
    int32_t minX = INT_MAX, minY = INT_MAX, maxX = INT_MIN, maxY = INT_MIN;
    int32_t level = -1;

    ifaces::ObjectTrackerHost *const lead = tracker->GetLeadHost();
    const PartTile origin = TileOf(lead);
    for (ifaces::ObjectTrackerHost *host = lead; host; host = host->GetNextHost()) {
        Object *const part = host->GetMainObject();
        PartTile step = TileOf(host);
        step = {step.x - origin.x, step.y - origin.y, step.level - origin.level};
        objecttool::RotateTileStep(turn, &step.y, &step.x); // the parts' tiles have the axes the other way round
        const WorldTile tile{base.x + step.x, base.y + step.y, base.level + step.level, kWholeTile};
        if (!mWorldDB->IsInside(&tile)) continue;

        fitFloors(part, tile);
        minX = std::min(minX, tile.x);
        minY = std::min(minY, tile.y);
        maxX = std::max(maxX, tile.x);
        maxY = std::max(maxY, tile.y);
        level = tile.level;
        RaiseCeiling(part, &tile);
        if (flattensGround) FlattenGround(part, &tile);
    }
    if (goesUnderDecks && level == 1) LowerGroundUnderDeck(minX, minY, maxX, maxY, level);
}
