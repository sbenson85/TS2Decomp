// The sledgehammer (src/ts/cTSUserToolSledgeHammer.h). Built for size, as the original is.
#include "ts/cTSUserToolSledgeHammer.h"

#include "compgeom/CompGeom.h" // NearlyEqual
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cTSObject.h"
#include "rz/StaticGetters.h" // GetWorldDB
#include "sg/cObject.h"
#include "ts/ObjectPlacementPermissions.h"
#include "ts/ObjectSale.h"
#include "ts/ObjectToolQueries.h"
#include "ts/RoofPicking.h"
#include "ts/UndoRecords.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cITSProductBuildStructures.h" // DeckKind
#include "ts/cTSUserToolDeckFoundation.h"
#include "ts/cTSUserToolFloorPatternLaying.h"
#include "ts/cTSUserToolUndoableAwning.h"
#include "ts/cTSUserToolUndoableCurvedPool.h"
#include "ts/cTSUserToolUndoableDeckFoundation.h"
#include "ts/cTSUserToolUndoableFloorPattern.h"
#include "ts/cTSUserToolUndoableModularStairs.h"
#include "ts/cTSUserToolUndoableObject.h"
#include "ts/cTSUserToolUndoableRoof.h"
#include "ts/cTSUserToolUndoableWall.h"
#include "world/DeckFoundationHelpers.h"
#include "world/ObjectPlacementRules.h"
#include "world/RoofHelpers.h"
#include "world/TileCorners.h"
#include "world/WallPlacement.h"
#include "world/WallPlacementRules.h"
#include "world/WallPlacementShapes.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldLotQueries.h"
#include "world/WorldService.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileRects.h"
#include "world/cPartitionManager.h"
#include "world/cWorldCurvedPool.h"
#include "world/cWorldRoof.h"

#include <cfloat>
#include <vector>

using nTSWorld::cIPartitionManager;
using nTSWorld::cIWorldCurvedPool;
using nTSWorld::cIWorldDB;
using nTSWorld::cIWorldRoof;
using nTSWorld::LayerVertex;
using nTSWorld::WorldPoint;
using nTSWorld::WorldTile;
using ObjectPlacement::SnapErrorReport;
using ObjectPlacement::SnapState;
using undorecords::Renew;
using worldmath::TileQuadrant;
using worldmath::Above;
using worldstructure::WallSegment;

namespace {

constexpr int8_t kWholeTile = 0xf;
constexpr uint32_t kNoAwning = ~0u;
constexpr uint32_t kNoDeck = ~0u;

// cTSObject::ObjectKind
constexpr int32_t kModularStairsKind = 0xb;
constexpr int32_t kModularStairsPortalKind = 0xc;

// What the catalogue calls the decks that are removed.
constexpr uint32_t kFoundationProduct = 0;
constexpr uint32_t kDeckProduct = 2;
constexpr uint32_t kPoolProduct = 6;
constexpr uint32_t kStageProduct = 8;
constexpr uint32_t kCurvedPoolProduct = 10;

constexpr uint32_t kPoolWallId = 0x1d; // worldcatalog::IsUnidentifiedWallId

// A snap error.
constexpr int32_t kCannotWallPool = 0x83;

constexpr uint32_t kWallsChanged = 1;    // PostWorldChangedMessage
constexpr uint32_t kSledgehammerTool = 1; // wallplacement::RemoveWalls: DeleteTools

// The roof types that stand on their own; the others grow together with their neighbours, with walls between them.
bool IsRoundRoof(int32_t type) { return type == 7 || type == 8 || type == 9 || type == 22; }

TileQuadrant QuadrantsOf(const WorldTile &tile)
{
    return {tile.x, tile.y, tile.level, static_cast<uint8_t>(tile.segments)};
}

WorldTile TileOf(const TileQuadrant &tile)
{
    return {tile.x, tile.y, tile.level, static_cast<int8_t>(tile.quadrant)};
}

LayerVertex CentreOf(const TileQuadrant &tile)
{
    LayerVertex centre;
    worldmath::QuadrantCentre(&centre.x, &tile);
    return centre;
}

// ---- the deck tool's (cTSUserToolDeckFoundation, lane 261225zp) ----

float DeckElevation(const LayerVertex &position, DeckKind kind)
{
    return deckfoundation::DeckElevation(&position, kind);
}

bool CanRemoveStage(const TileQuadrant &tile, SnapState *report)
{
    return deckfoundation::CanRemoveStage(&tile, report);
}

} // namespace

// 0x6af361
cTSUserToolSledgeHammer::cTSUserToolSledgeHammer() : mRoofId(-1) {}

// 0x6af380
cTSUserToolSledgeHammer::~cTSUserToolSledgeHammer() noexcept = default;

// 0x6b0a0e
cIGZUnknown *__cdecl cTSUserToolSledgeHammer::Create() { return new cTSUserToolSledgeHammer; }

// 0x6b0a43
uint32_t cTSUserToolSledgeHammer::UnidentifiedSlot15() { return kClassId; }

// 0x6b0dd5
bool cTSUserToolSledgeHammer::PickOther(const int32_t *point, float distance, uint32_t *kind)
{
    return PickRoofAt(this, point, distance, &mRoofId, &mRoofPoint, kind);
}

// 0x6b0b73
void cTSUserToolSledgeHammer::OnEventUp(const int32_t *pos)
{
    using ObjectPlacement::ObjectTraits;

    cTSUserToolBuyBuild::OnEventUp(pos);
    UpdateTarget(pos[0], pos[1]);
    if (!mHasTarget) return;
    Unhighlight();

    switch (mKind) {
    case kFloor:
    case kCeiling: DemolishFloor(); break;
    case kWallPattern:
    case kWallPart: DemolishWall(); break;
    case kObject: {
        ifaces::cTSObject *const object = mObject->GetOwner();
        if (!object) break;
        if (ObjectTraits::IsPlacementType76(object)) DemolishElevator();
        else if (objecttool::IsLinkable(object, false)) DemolishLinkedObjects();
        else if (object->ObjectKind() == kModularStairsKind || object->ObjectKind() == kModularStairsPortalKind)
            DemolishStairs();
        else DemolishObject();
        break;
    }
    case kAwning: DemolishAwning(); break;
    case kRoof: DemolishRoof(); break;
    default: break;
    }
    SetCursor(ToolCursor());
    mHasTarget = false;
}

void cTSUserToolSledgeHammer::Finish(bool removed, cTSUserToolUndoable *record, const SnapState &report)
{
    if (removed) {
        PushUndoable(record);
    } else {
        UserToolBuyBuildHelpers::ShowSnapErrors(this, &report, 1);
        record->Shutdown();
    }
}

// ---- objects ----

template <class Sell> void cTSUserToolSledgeHammer::DemolishObjectBy(Sell sell)
{
    cRZAutoRefCount<cTSUserToolUndoableObject> record;
    Renew(record, mUndoManager);
    SnapState report;
    const bool sold = sell(mObject->GetOwner(), record.Get(), mUndoManager, &report);
    Finish(sold, record.Get(), report);
}

// 0x6afb4c
void cTSUserToolSledgeHammer::DemolishElevator() { DemolishObjectBy(objectsale::SellElevator); }

// 0x6afc16
void cTSUserToolSledgeHammer::DemolishLinkedObjects() { DemolishObjectBy(objectsale::SellLinkedObjects); }

// 0x6afe24
void cTSUserToolSledgeHammer::DemolishObject() { DemolishObjectBy(objectsale::SellObject); }

// 0x6afd3e
void cTSUserToolSledgeHammer::DemolishStairs()
{
    const auto group = static_cast<uint32_t>(mObject->GetOwner()->GetGroupIndex());
    SnapState report;
    cRZAutoRefCount<cTSUserToolUndoableModularStairs> record;
    Renew(record, mUndoManager);
    const bool pickedUp = placementrules::PickUpGroup(group, record.Get(), &report);
    Finish(pickedUp, record.Get(), report);
}

// ---- awnings ----

// 0x6af3ad
void cTSUserToolSledgeHammer::DemolishAwning()
{
    cRZAutoRefCount<cTSUserToolUndoableAwning> record;
    Renew(record, mUndoManager);
    const WorldTile tile{mAwningTile.x, mAwningTile.y, mAwningTile.level};
    record->SetAwning(&tile, &kNoAwning);

    // The awnings next to it get pieces with an end there.
    auto *const world = static_cast<cIWorldDB *>(::GetWorldDB());
    cIPartitionManager *const partitions = world->GetPartitions();
    const WorldTile neighbours[] = {
        {tile.x - 1, tile.y, tile.level},
        {tile.x + 1, tile.y, tile.level},
        {tile.x, tile.y - 1, tile.level},
        {tile.x, tile.y + 1, tile.level},
    };
    bool fits = true;
    for (const WorldTile &neighbour : neighbours) {
        fits = fits && wallplacement::ResetAwningFrom(&neighbour, world, partitions, record.Get());
    }
    if (fits && wallplacement::DoAwningsFit(record.Get(), world)) {
        PushUndoable(record.Get());
    } else {
        record->Commit();
        record->Shutdown();
    }
}

// ---- floors ----

// 0x6af51d
void cTSUserToolSledgeHammer::DemolishFloor()
{
    using deckfoundation::RemoveDeck;

    const TileQuadrant tile = QuadrantsOf(mTile);
    TileCoord from{tile.x, tile.y, tile.level};
    TileCoord to{tile.x + 1, tile.y + 1, tile.level};
    LayerVertex centre = CentreOf(tile);
    const LayerVertex centreBelow{centre.x, centre.y, centre.level - 1};
    const WorldTile below = Above(mTile, -1);

    cRZAutoRefCount<cTSUserToolUndoableDeckFoundation> decks;
    Renew(decks, mUndoManager);
    SnapState report;
    bool removed;
    if (tile.level < 0 && worldheights::IsDeckFoundationTile(&tile)) {
        // The bottom of a pool, which belongs to the ground.
        from.level = to.level = centre.level = 0;
        auto *const curvedPools = static_cast<cIWorldCurvedPool *>(worldsvc::GetWorldDB()->GetCurvedPools());
        int32_t curvedPoolId = -1;
        if (curvedPools->FindPoolAt(centre.x, centre.y, &curvedPoolId)) {
            const nTSWorld::CurvedPoolRecord *const pool = curvedPools->GetPool(curvedPoolId);
            if (pool) DemolishCurvedPool(*pool, centre, decks.Get(), &report);
            return;
        }
        removed = RemovePool(kPoolProduct, from, to, centre, decks.Get(), &report);
    } else if (below.level == 0 && worldheights::TileHasDeckKind2(&below)) {
        --from.level;
        --to.level;
        removed = RemoveDeck(kFoundationProduct, &from, &to, DeckElevation(centreBelow, DeckKind::Foundation),
                             decks.Get(), &report);
    } else if (below.level >= 0 && worldheights::TileHasDeckKind1(&below)) {
        --from.level;
        --to.level;
        removed = RemoveDeck(kDeckProduct, &from, &to, DeckElevation(centreBelow, DeckKind::Deck), decks.Get(), &report);
    } else if (worldheights::IsDeckFoundationKind4Tile(&tile)) {
        const TileQuadrant wholeTile{tile.x, tile.y, tile.level, kWholeTile};
        removed = CanRemoveStage(wholeTile, nullptr) &&
                  RemoveDeck(kStageProduct, &from, &to, DeckElevation(centre, DeckKind::Stage), decks.Get(), &report);
        if (removed) RebuildFloor(centre.level);
    } else {
        DemolishFloorPattern(&report);
        decks->Shutdown();
        UserToolBuyBuildHelpers::ShowSnapErrors(this, &report, 1);
        return;
    }
    Finish(removed, decks.Get(), report);
}

// The tiles from `from` to, but not including, `to` become ground again.
bool cTSUserToolSledgeHammer::RemovePool(uint32_t product, const TileCoord &from, const TileCoord &to,
                                         const LayerVertex &centre, cTSUserToolUndoableDeckFoundation *decks,
                                         SnapState *report)
{
    // Checked with the row and the column at `to`: something in the way there keeps the pool as well.
    const TileCoord first{from.x, from.y, from.level - 1};
    const TileCoord last{to.x, to.y, to.level - 1};
    bool isClear = true;
    worlditer::TileBoxIterator box;
    for (box.Construct(&first, &last); !box.Done(); box.Next()) {
        TileCoord bottom;
        box.Get(&bottom);
        const WorldTile tile{bottom.x, bottom.y, bottom.level};
        if (!worldstructure::IsDeckTileClear(&tile, true, report)) isClear = false;
    }
    return isClear && CanPlacePoolWalls(&from, &to, report) &&
           deckfoundation::RemoveDeck(product, &from, &to, DeckElevation(centre, DeckKind::Pool), decks, report);
}

// All four tiles of the curved pool go.
void cTSUserToolSledgeHammer::DemolishCurvedPool(const nTSWorld::CurvedPoolRecord &pool, const LayerVertex &centre,
                                                 cTSUserToolUndoableDeckFoundation *decks, SnapState *report)
{
    const TileCoord from{pool.mTile[0] - 1, pool.mTile[1] - 1, 0};
    const TileCoord to{pool.mTile[0] + 1, pool.mTile[1] + 1, 0};
    if (RemovePool(kCurvedPoolProduct, from, to, centre, decks, report)) {
        decks->SetCost(decks->UnidentifiedFlooredValue() / 4); // it has the price of one tile
        cRZAutoRefCount<cTSUserToolUndoableCurvedPool> record;
        Renew(record, mUndoManager);
        if (record->RemovePool(pool.mId)) {
            UserToolBuyBuildHelpers::AddPostChild(record.Get(), decks);
            PushUndoable(record.Get());
            return;
        }
        record->Shutdown();
    }
    Finish(false, decks, *report);
}

void cTSUserToolSledgeHammer::DemolishFloorPattern(SnapState *report)
{
    cRZAutoRefCount<cTSUserToolUndoableFloorPattern> record;
    Renew(record, mUndoManager);
    const nTSWorld::WorldName noPattern = worldsvc::GetWorldDB()->GetEmptyPatternName();
    const WorldTile wholeTile{mTile.x, mTile.y, mTile.level, kWholeTile};
    if (floorlaying::TryLayFloor(&noPattern, &wholeTile, record.Get(), report, this)) PushUndoable(record.Get());
}

// 0x6b0c88
bool cTSUserToolSledgeHammer::CanPlacePoolWalls(const TileCoord *from, const TileCoord *to, SnapState *state)
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    const auto deckOn = [world](const WorldTile &tile, bool isInside) {
        return isInside ? world->GetDeckFoundation(&tile) : kNoDeck;
    };

    wallplacement::WallList walls;
    wallplacement::OutlineArea(DeckKind::Pool, false, from, to, &walls);
    bool allowed = true;
    for (const WallSegment &wall : walls) {
        TileQuadrant front;
        TileQuadrant back;
        worldrect::SegmentToQuadrants(&front, &wall.from.x);
        worldrect::ReversedSegmentToQuadrants(&back, &wall.from.x);
        const WorldTile frontTile = TileOf(front);
        const WorldTile backTile = TileOf(back);
        const bool isFrontInside = world->IsInside(&frontTile);
        const bool isBackInside = world->IsInside(&backTile);
        const uint32_t frontDeck = deckOn(frontTile, isFrontInside);
        const uint32_t backDeck = deckOn(backTile, isBackInside);
        if (frontDeck == kNoDeck && backDeck == kNoDeck && !worldlot::AnyQuadrantIsDeckFoundation(&front)) continue;
        if (CanPlacePoolWall(&wall, state)) continue;
        if (!state) return false;
        allowed = false;
    }
    return allowed;
}

// 0x6b0ab1
bool cTSUserToolSledgeHammer::CanPlacePoolWall(const WallSegment *wall, SnapState *state)
{
    SnapState reasons;
    if (wallplacement::CanPlaceWall(wall, &kPoolWallId, &reasons)) return true;
    if (reasons.Reports().empty()) return false;
    const SnapErrorReport &worst = *reasons.Reports().begin();
    if (worst.Code() == wallplacement::kAlreadyBuilt) return true;
    if (state) state->Add(SnapErrorReport(kCannotWallPool, worst.Position()));
    return false;
}

// ---- walls ----

// 0x6b02bc
void cTSUserToolSledgeHammer::DemolishWall()
{
    const WallSegment segment = mSegment;
    cIPartitionManager *const partitions = worldsvc::GetWorldDB()->GetPartitions();
    const uint32_t wallId = partitions->GetWallId(&segment);
    if (mKind == kWallPattern) {
        TileQuadrant tile;
        if (!floorlaying::SameName({mWallPattern}, partitions->GetWallRecord(&segment))) {
            worldrect::ReversedSegmentToQuadrants(&tile, &segment.from.x);
            DemolishFloorAt(tile); // the other side of a deck's
            return;
        }
        if (sledgehammer::IsWallUnderDeck(&wallId)) {
            worldrect::ReversedSegmentToQuadrants(&tile, &segment.from.x);
            ++tile.level;
            DemolishFloorAt(tile);
            return;
        }
        if (worldcatalog::IsUnidentifiedWallId(&wallId)) { // a pool's
            worldrect::SegmentToQuadrants(&tile, &segment.from.x);
            DemolishFloorAt(tile);
            return;
        }
    }

    cRZAutoRefCount<cTSUserToolUndoableWall> walls;
    Renew(walls, mUndoManager);
    cRZAutoRefCount<cTSUserToolUndoableAwning> awnings;
    Renew(awnings, mUndoManager);
    SnapState report;
    LayerVertex end;
    if (wallplacement::RemoveWalls(&segment.from, &segment.to, wallplacement::RemovedKind::Walls, &end, walls.Get(),
                                   awnings.Get(), &report, kSledgehammerTool) &&
        !walls->mWalls.empty()) {
        UserToolBuyBuildHelpers::AddMidChild(walls.Get(), awnings.Get());
        PushUndoable(walls.Get());
    } else {
        walls->Commit();
        awnings->Commit();
        walls->PostWorldChangedMessage(kWallsChanged);
        UserToolBuyBuildHelpers::ShowSnapErrors(this, &report, 1);
        walls->Shutdown();
        awnings->Shutdown();
    }
    walls->PostWorldChangedMessage(kWallsChanged);
}

void cTSUserToolSledgeHammer::DemolishFloorAt(const TileQuadrant &tile)
{
    mTile = TileOf(tile);
    DemolishFloor();
}

// ---- roofs ----

// 0x6afeee
void cTSUserToolSledgeHammer::DemolishRoof()
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    auto *const roofs = static_cast<cIWorldRoof *>(world->GetRoofs());
    WorldPoint point;
    worldmath::WithTileValue(reinterpret_cast<int32_t *>(&point), reinterpret_cast<const int32_t *>(&mRoofPoint));
    const nTSWorld::tRoofObject *const roof = roofs->GetRoof(mRoofId);

    cRZAutoRefCount<cTSUserToolUndoableRoof> record;
    Renew(record, mUndoManager);
    if (IsRoundRoof(roof->mType)) {
        if (record->RemoveRoof(static_cast<int32_t>(roof->mRoofId), true)) PushUndoable(record.Get());
        else record->Shutdown();
        return;
    }

    // Roofs that meet were built as one. Those that are as high at the point, on this level and those beside it, go together.
    point.level = static_cast<int32_t>(roof->mLevel);
    const float height = roofs->RoofHeightAt(mRoofId, point.x, point.y, point.level, true);
    cRZAutoRefCount<cTSUserToolUndoableWall> removedWalls;
    Renew(removedWalls, mUndoManager);
    cRZAutoRefCount<cTSUserToolUndoableWall> builtWalls;
    Renew(builtWalls, mUndoManager);
    SnapState report;
    bool removed = false;
    for (int32_t step = -1; step <= 1; ++step) {
        const int32_t at = point.level + step - world->GetMinLevel();
        if (at < 0 || at >= world->GetLevelCount()) continue;
        nTSWorld::RoofIds ids;
        roofs->GetRoofIdsOnLevel(&ids, at, false);
        std::vector<int32_t> sameHeight;
        std::vector<int32_t> gabled;
        for (const int32_t id : ids) {
            const float otherHeight =
                roofs->RoofContainsPoint(id, &point.x) ? roofs->RoofHeightAt(id, point.x, point.y, at, true) : FLT_MAX;
            if (nGZCompGeom::NearlyEqual(height, otherHeight)) sameHeight.push_back(id);
            else if (roofs->HasGableEnds(id)) gabled.push_back(id);
        }
        removed |= roofplacement::RemoveRoofs(&sameHeight, &gabled, record.Get(), removedWalls.Get(), builtWalls.Get(),
                                              &report, true);
    }
    if (removed) {
        UserToolBuyBuildHelpers::AddPreChild(record.Get(), removedWalls.Get());
        UserToolBuyBuildHelpers::AddPostChild(record.Get(), builtWalls.Get());
        PushUndoable(record.Get());
    } else {
        UserToolBuyBuildHelpers::ShowSnapErrors(this, &report, 1);
        removedWalls->Shutdown();
        builtWalls->Shutdown();
        record->Shutdown();
    }
}
