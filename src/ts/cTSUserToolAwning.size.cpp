// The tool that lays awnings (src/ts/cTSUserToolAwning.h). Built for size, as the original is.
#include "ts/cTSUserToolAwning.h"

#include "compgeom/CompGeom.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters2.h"   // GetCachedSingletonB
#include "ts/UndoRecords.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSProductBuildStructures.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSObjectFootprint.h"
#include "ui/cTSMainToolbar.h"
#include "world/FloorElevationRules.h"
#include "world/WorldHeights.h"
#include "world/WorldIterators.h"
#include "world/WorldLotQueries.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldService.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"
#include "world/cPartitionManager.h"

using nGZCompGeom::NearlyEqual;
using nTSWorld::cIPartitionManager;
using nTSWorld::cIWorldDB;
using nTSWorld::LayerVertex;
using nTSWorld::WorldCell;
using nTSWorld::WorldPoint;
using nTSWorld::WorldTile;
using ObjectPlacement::SnapState;
using toolparts::AreaCorners;
using toolparts::AreaMode;
using toolparts::TileBox;
using toolparts::TileOf;
using worldstructure::WallSegment;

namespace {

constexpr const char *kCreateCursor = "awningDrawCreate";
constexpr const char *kCreateCursorActive = "awningDrawCreateActive";
constexpr const char *kDemolishCursor = "deckDrawDemolish";
constexpr const char *kDemolishCursorActive = "deckDrawDemolishActive";

constexpr int32_t kWallsUp = 2;                // the toolbar's view
constexpr uint32_t kCornerChecks = 0x2bb7;     // what is asked before a corner is moved (floorelevation::Check)
constexpr float kBoxAboveWall = 0.1f;          // of the preview, on the ground level
constexpr float kBoxHeight = 3.0f;             // on the others
constexpr uint32_t kEveryKind = 3;             // of a road lot's zones
constexpr uint32_t kHiddenAttribute = 0x22;   // not 0: a hidden object; 0x698581 lets it stand there
constexpr float kPoleRadius = 0.05f;
constexpr float kPoleRadiusSquared = 0.0025000002f;

cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

LayerVertex VertexAt(int32_t x, int32_t y, int32_t level)
{
    return {static_cast<float>(x), static_cast<float>(y), level};
}

// A rectangle of a footprint.
struct Rect {
    float x1, y1, x2, y2;
};
bool IsEmpty(const Rect &rect) { return rect.x1 >= rect.x2 || rect.y1 >= rect.y2; }

// The pole reaches into the rectangle.
bool PoleTouches(const LayerVertex &pole, const Rect &rect)
{
    if (IsEmpty(rect)) return false;
    if (pole.x - kPoleRadius > rect.x2 || rect.x1 > pole.x + kPoleRadius) return false;
    if (pole.y - kPoleRadius > rect.y2 || rect.y1 > pole.y + kPoleRadius) return false;
    if ((rect.x1 <= pole.x && pole.x <= rect.x2) || (rect.y1 <= pole.y && pole.y <= rect.y2)) return true;
    const float dx = pole.x < rect.x1 ? pole.x - rect.x1 : pole.x - rect.x2;
    const float dy = pole.y < rect.y1 ? pole.y - rect.y1 : pole.y - rect.y2;
    return dx * dx + dy * dy < kPoleRadiusSquared;
}

// (0x697f4b: the footprint's extent, which begins as that of no rectangles.)
bool ObjectStandsInPole(ifaces::cTSObject *obstacle, const LayerVertex &pole)
{
    const auto notch = static_cast<uint32_t>(obstacle->GetFacingNotch());
    float position[3];
    obstacle->GetDefinitionKey(position);
    RectBuffer footprint;
    // The two declarations are of the same class.
    cTSObjectFootprintAdapters::BuildFootprint(reinterpret_cast<::cTSObject *>(obstacle), position, &notch,
                                               reinterpret_cast<FootprintCache *>(&footprint));

    if (!PoleTouches(pole, {footprint.mMinX, footprint.mMinY, footprint.mMaxX, footprint.mMaxY})) return false;
    const auto *const end = reinterpret_cast<const Rect *>(footprint.mEnd);
    for (auto *rect = reinterpret_cast<const Rect *>(footprint.mBegin); rect != end; ++rect) {
        if (PoleTouches(pole, *rect)) return true;
    }
    return false;
}

} // namespace

// 0x697f69
cTSUserToolAwning::cTSUserToolAwning() = default;

// 0x69802b
cTSUserToolAwning::~cTSUserToolAwning() noexcept = default;

// 0x6982e6
cIGZUnknown *__cdecl cTSUserToolAwning::Create() { return new cTSUserToolAwning; }

// 0x698329
bool cTSUserToolAwning::Init(uint32_t a1)
{
    cTSUserToolGroundCursor::Init(a1);
    cITSCatalog *const catalog = TSGlobals()->GetCatalog();
    mAwningId = static_cast<cITSProductAwning *>(catalog->FindAwningByKey(toolparts::ChosenId(a1)))->GetAwningId();
    mChosenMode = AreaMode::kCreate;
    mMode = AreaMode::kCreate;
    mDragging = false;
    ReplaceCursorEffect(kCreateCursor);
    ApplyMode();
    if (!mAwnings) undorecords::Renew(mAwnings, mUndoManager);
    if (!mHeights) undorecords::Renew(mHeights, mUndoManager);

    cITSMainToolbar *const toolbar = Toolbar();
    mSavedView = toolbar->View();
    toolbar->SetView(kWallsUp);
    return true;
}

// 0x699721
bool cTSUserToolAwning::Shutdown()
{
    if (mAwnings) {
        mAwnings->Shutdown();
        mAwnings = nullptr;
    }
    if (mHeights) {
        mHeights->Shutdown();
        mHeights = nullptr;
    }
    // The player may have chosen another view since.
    cITSMainToolbar *const toolbar = Toolbar();
    if (toolbar->View() == kWallsUp && mSavedView != kWallsUp) toolbar->SetView(mSavedView);
    return cTSUserToolGroundCursor::Shutdown();
}

// 0x69831b
uint32_t cTSUserToolAwning::UnidentifiedSlot15() { return kClassId; }

// 0x6997b8
void cTSUserToolAwning::UnidentifiedSlot11(uint32_t command)
{
    switch (static_cast<uint16_t>(command)) {
    case toolparts::kCommandCreate: mChosenMode = AreaMode::kCreate; break;
    case toolparts::kCommandDemolish: mChosenMode = AreaMode::kDemolish; break;
    }
    if (!mDragging) ApplyMode();
}

// 0x698134 (folded)
void cTSUserToolAwning::OnActivateTool()
{
    cTSUserToolGroundCursor::OnActivateTool();
    mBox.AddToScene();
}

// 0x6981b5
void cTSUserToolAwning::OnDeactivateTool()
{
    cTSUserToolGroundCursor::OnDeactivateTool();
    if (mAwnings) mAwnings->Commit();
    if (mHeights) mHeights->Commit();
    mBox.RemoveFromScene();
    toolparts::HideDisplays(this);
}

// 0x6980c8
void cTSUserToolAwning::UnidentifiedSlot50()
{
    mMayStay = false;
    if (mAwnings) mAwnings->Commit();
    if (mHeights) mHeights->Commit();
    toolparts::HideDisplays(this);
    FinishDrag();
    mBox.Clear();
}

// 0x6968e9 (folded)
void cTSUserToolAwning::UnidentifiedSlot55(GroundCursorPos *pos)
{
    const GroundCursorPos position = toolparts::RoundedPosition(pos);
    PlaceCursorEffect(&position);
}

// 0x6989ea
void cTSUserToolAwning::UnidentifiedSlot56(GroundCursorPos *pos)
{
    const GroundCursorPos position = toolparts::RoundedPosition(pos);
    StartDrag(&position);
    toolparts::SpawnPoof(this, position);
    toolparts::PlayToolSound(ts2_rva_10de5ec);
    ReplaceCursorEffect(IsCreating() ? kCreateCursorActive : kDemolishCursorActive);
}

// 0x698c62
void cTSUserToolAwning::UnidentifiedSlot57(void *pos)
{
    if (mUnidentified4C) return;
    toolparts::HideDisplays(this);
    mBox.Clear();
    if (!mMayStay && !mAffordable) ShowErrorTooltip(false);
    FinishDrag();
    ReplaceCursorEffect(IsCreating() ? kCreateCursor : kDemolishCursor);

    const GroundCursorPos position = toolparts::RoundedPosition(static_cast<const GroundCursorPos *>(pos));
    toolparts::SpawnPoof(this, position);
    if (mMayStay) toolparts::PlayToolSound(ts2_rva_10de5f0);
    PlaceCursorEffect(&position);
}

// 0x698a70
void cTSUserToolAwning::UnidentifiedSlot58(GroundCursorPos *pos)
{
    if (mUnidentified4C) return;
    const GroundCursorPos position = toolparts::RoundedPosition(pos);
    if (!toolparts::IsSamePlace(position, mLast)) {
        toolparts::PlayToolSound(ts2_rva_10de5f4);
        mLast = position;
    }
    if (toolparts::IsSamePlace(mStart, mLast)) return;
    mMayStay = PreviewArea(&position);
    if (!mMayStay) {
        if (mAwnings) mAwnings->Commit();
        if (mHeights) mHeights->Commit();
    }
    PlaceCursorEffect(&position);
}

// 0x699a0d
void cTSUserToolAwning::ApplyMode()
{
    mMode = mChosenMode;
    if (IsCreating()) {
        ReplaceCursorEffect(mButtonDown ? kCreateCursorActive : kCreateCursor);
    } else {
        ReplaceCursorEffect(mButtonDown ? kDemolishCursorActive : kDemolishCursor);
    }
}

// 0x699787
void cTSUserToolAwning::StartDrag(const GroundCursorPos *position)
{
    mDragging = true;
    mStart = *position;
    mWallHeight = worldsvc::GetWorldDB()->GetWallHeight();
}

// 0x698dbc
bool cTSUserToolAwning::PreviewArea(const GroundCursorPos *position)
{
    const AreaCorners corners = toolparts::CornersOf(mStart, *position);
    mTiles.SetFrom(corners);
    RemoveAllTooltips();

    SnapState report;
    const bool allowed = IsCreating() ? LayAwnings(&report) : TakeDownAwnings(&report);
    if (allowed) {
        UpdateCost();
    } else {
        UserToolBuyBuildHelpers::ShowSnapErrors(this, &report, 1);
        if (mTiles.IsSingleCorner()) toolindicators::ShowCost(this, 0);
    }
    const GroundCursorPos low = toolparts::RoundedPosition(&corners.low);
    const GroundCursorPos high = toolparts::RoundedPosition(&corners.high);
    toolindicators::ShowRectangle(this, static_cast<int32_t>(high.x), static_cast<int32_t>(high.y),
                                  static_cast<int32_t>(low.x), static_cast<int32_t>(low.y), false);
    mBox.Show(corners, mStart, allowed, mWallHeight + kBoxAboveWall, kBoxHeight);
    return allowed && mAffordable;
}

// 0x698985
bool cTSUserToolAwning::LayAwnings(SnapState *report)
{
    mAwnings->Commit();
    mHeights->Commit();
    const WorldPoint start{mStart.x, mStart.y, mStart.level};
    const auto height = static_cast<float>(worldheights::GroundHeightAt(&start));
    return LevelCorners(height, report) && SetAwnings(&mAwningId) && CheckAwnings();
}

// 0x698405
bool cTSUserToolAwning::TakeDownAwnings(SnapState *)
{
    mAwnings->Commit();
    mHeights->Commit();
    return SetAwnings(&kNoAwning) && CheckAwnings();
}

// 0x698253
void cTSUserToolAwning::FinishDrag()
{
    if (mMayStay) {
        UserToolBuyBuildHelpers::AddPreChild(mAwnings.Get(), mHeights.Get());
        PushUndoable(mAwnings.Get());
    } else {
        mAwnings->Shutdown();
        mHeights->Shutdown();
    }
    undorecords::Renew(mAwnings, mUndoManager);
    undorecords::Renew(mHeights, mUndoManager);
    mDragging = false;
    ApplyMode();
}

// 0x698d53
void cTSUserToolAwning::UpdateCost()
{
    const int32_t cost = mAwnings->GetTotalCost();
    toolindicators::ShowCost(this, cost);
    mAffordable = UserToolBuyBuildHelpers::CanAfford(cost);
}

// 0x6997e2
bool cTSUserToolAwning::LevelCorners(float height, SnapState *report)
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    for (TileBox corners(mTiles.mFirst, mTiles.mEnd); !corners.Done(); corners.Next()) {
        const WorldTile corner = TileOf(corners.Get());
        if (NearlyEqual(world->GetElevation(&corner), height)) continue;
        if (corner.level != 0) return false;
        if (!floorelevation::CanSetElevation(&corner, height, kCornerChecks, report)) return false;
        mHeights->MoveCorner(&corner, height, true, 0);
    }
    return true;
}

// 0x6991f3
bool cTSUserToolAwning::SetAwnings(const uint32_t *awningId)
{
    const WorldCell first = mTiles.mFirst;
    const WorldCell last = mTiles.Last();
    cIWorldDB *const world = worldsvc::GetWorldDB();
    cIPartitionManager *const partitions = world->GetPartitions();

    for (TileBox tiles(first, last); !tiles.Done(); tiles.Next()) {
        const WorldTile tile = TileOf(tiles.Get());
        const uint32_t there = world->GetAwning(&tile);
        if (IsCreating() && there != kNoAwning && there != mAwningId) {
            mAwnings->Commit();
            return false;
        }
        mAwnings->SetAwning(&tile, awningId);
    }

    for (TileBox tiles(first, last); !tiles.Done(); tiles.Next()) {
        const WorldCell tile = tiles.Get();
        const WorldCell west{tile.x - 1, tile.y, tile.level};
        const WorldCell east{tile.x + 1, tile.y, tile.level};
        const WorldCell south{tile.x, tile.y - 1, tile.level};
        const WorldCell north{tile.x, tile.y + 1, tile.level};
        const bool spread = (tile.x != first.x || SpreadTo(&west, world, partitions)) &&
                            (tile.x != last.x || SpreadTo(&east, world, partitions)) &&
                            (tile.y != first.y || SpreadTo(&south, world, partitions)) &&
                            (tile.y != last.y || SpreadTo(&north, world, partitions));
        if (!spread) {
            mAwnings->Commit();
            return false;
        }
    }
    return true;
}

// 0x699403
bool cTSUserToolAwning::SpreadTo(const WorldCell *cell, cIWorldDB *world, cIPartitionManager *partitions)
{
    const auto [x, y, level] = *cell;
    const WorldTile tile = TileOf(*cell);
    if (!world->IsInterior(&tile)) return true;
    const nTSWorld::WorldPair there = world->GetAwningPair(&tile);
    // A tile whose awning has just been changed has no piece yet: it has been here.
    if (there.first == kNoAwning || there.second == kNoAwning) return true;
    if (IsCreating() && there.first != mAwningId) return false;

    // Taking down the area's awnings leaves this tile its own. Set again, it gets a new piece.
    const uint32_t awningId = IsCreating() ? mAwningId : world->GetAwning(&tile);
    mAwnings->SetAwning(&tile, &awningId);

    struct Side {
        WallSegment wall;
        WorldCell beyond;
    };
    const Side sides[] = {
        {{VertexAt(x, y + 1, level), VertexAt(x + 1, y + 1, level)}, {x, y + 1, level}},
        {{VertexAt(x, y, level), VertexAt(x, y + 1, level)}, {x - 1, y, level}},
        {{VertexAt(x, y, level), VertexAt(x + 1, y, level)}, {x, y - 1, level}},
        {{VertexAt(x + 1, y, level), VertexAt(x + 1, y + 1, level)}, {x + 1, y, level}},
    };
    for (const Side &side : sides) {
        if (!partitions->HasWallSegment(&side.wall) && !SpreadTo(&side.beyond, world, partitions)) return false;
    }
    return true;
}

// 0x699901
bool cTSUserToolAwning::CheckAwnings()
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    nTSWorld::WorldCellList changed;
    mAwnings->ListTiles(&changed);

    for (const WorldCell &cell : changed) {
        const WorldTile tile = TileOf(cell);
        if (world->GetAwning(&tile) == kNoAwning) continue;
        if (worldlot::GetOrComputeAwningIndex(&tile, world) == kNoAwning) {
            mAwnings->Commit();
            return false;
        }
    }
    for (const WorldCell &cell : changed) {
        const WorldTile tile = TileOf(cell);
        if (!HasRoomForPoles(&tile, world)) {
            mAwnings->Commit();
            return false;
        }
    }
    return true;
}

// 0x698439
bool __cdecl cTSUserToolAwning::HasRoomForPoles(const WorldTile *tile, cIWorldDB *world)
{
    worldlot::GetOrComputeAwningIndex(tile, world); // the poles' query wants it chosen
    worldlot::LayerVertexVector poles;
    worldlot::TileEdgeQuery(tile, world, &poles);

    for (const LayerVertex &pole : poles) {
        worldmath::TileQuadrant quadrant;
        worldmath::PositionToTileQuadrant(&quadrant, &pole.x);
        const WorldTile under{quadrant.x, quadrant.y, quadrant.level, static_cast<int8_t>(quadrant.quadrant)};
        if (world->GetByteTile(&under)) return false;
        if (!world->HasAnyFloorOrGround(&under, under.segments, true) &&
            !worldstructure::StructureOrRoofAt(&under, nullptr)) {
            return false;
        }
        if (worldlot::AnyQuadrantIsDeckFoundationKind2(&quadrant)) return false;
        if (worldlot::AnyQuadrantIsDeckFoundationKind1(&quadrant)) return false;
        if (worldheights::IsLevelBelowDeckFoundation(&quadrant)) return false;
        const WorldPoint corner{static_cast<float>(tile->x), static_cast<float>(tile->y), tile->level};
        if (worldheights::IsPointInLotRoadZone(&corner, kEveryKind)) return false;

        WorldTile whole{};
        worldmath::PositionToTile(&whole.x, &pole.x);
        const int32_t count = world->CountObjects(&whole);
        for (int32_t index = 0; index < count; ++index) {
            auto *const object = static_cast<ifaces::cTSObject *>(worldobjects::TileObject(index, &whole, 1));
            if (!object || object->GetAttribute(kHiddenAttribute) != 0) continue;
            if (ObjectStandsInPole(object, pole)) return false;
        }
    }
    return true;
}
