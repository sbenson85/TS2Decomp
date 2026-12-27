// The tool that lays out garden plots (src/ts/cTSUserToolGardenPlot.h). Built for size, as the original is.
#include "ts/cTSUserToolGardenPlot.h"

#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cTSObject.h"
#include "simantics/SimGeometry.h"
#include "ts/NeighborQueries.h"
#include "ts/ObjectPlacementPermissions.h"
#include "ts/OwnedObjects.h"
#include "ts/UndoRecords.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cTSObject.h"
#include "world/WorldLotQueries.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"

using nTSWorld::cIWorldDB;
using nTSWorld::WorldCell;
using nTSWorld::WorldPoint;
using nTSWorld::WorldTile;
using ObjectPlacement::SnapState;
using toolparts::AreaCorners;
using toolparts::AreaMode;
using toolparts::TileBox;
using toolparts::TileOf;

namespace {

constexpr const char *kCreateCursor = "gardenPlotDrawCreate";
constexpr const char *kCreateCursorActive = "gardenPlotDrawCreateActive";
constexpr const char *kDemolishCursor = "deckDrawDemolish";
constexpr const char *kDemolishCursorActive = "deckDrawDemolishActive";

constexpr float kBoxAboveGround = 0.1f; // of the preview, on the ground level
constexpr float kBoxHeight = 0.25f;     // on the others
constexpr uint32_t kPriceField = 0x12;  // of an object's definition

using ObjectRecordRef = cRZAutoRefCount<cTSUserToolUndoableObject>;

GroundCursorPos CentreOf(const WorldCell &cell)
{
    GroundCursorPos centre;
    simgeom::TileCentre(&centre.x, &cell.x);
    return centre;
}

// Unturned, at the tile's centre.
bool MayStandAt(ifaces::cTSObject *plot, const GroundCursorPos &centre)
{
    const int32_t facing = 0;
    return placementrules::CanPlaceObject(plot, &centre.x, &facing, static_cast<float>(centre.level), nullptr);
}

bool IsAnimated(ifaces::cTSObject *plot)
{
    // The two declarations are of the same object. The answer is a byte.
    return static_cast<uint8_t>(reinterpret_cast<::cTSObject *>(plot)->HasActiveAnimationState()) != 0;
}

// The effect that goes with a plot that came or went.
void ShowPlotEffect(uint32_t effectGuid, ifaces::cTSObject *plot, const GroundCursorPos &centre)
{
    const WorldPoint point{centre.x, centre.y, centre.level};
    objecttool::CreateOwnedObject(effectGuid, plot, &point);
}

} // namespace

// 0x6b3edd
cTSUserToolGardenPlot::cTSUserToolGardenPlot() {}

// 0x6b3f92
cTSUserToolGardenPlot::~cTSUserToolGardenPlot() noexcept = default;

// 0x6b431d
cIGZUnknown *__cdecl cTSUserToolGardenPlot::Create() { return new cTSUserToolGardenPlot; }

// 0x6b43b2
bool cTSUserToolGardenPlot::Init(uint32_t a1)
{
    cTSUserToolGroundCursor::Init(a1);
    mPlotGuid = toolparts::ChosenId(a1);
    mChosenMode = AreaMode::kCreate;
    mMode = AreaMode::kCreate;
    mDragging = false;
    ReplaceCursorEffect(kCreateCursor);
    ApplyMode();
    if (!mPlots) undorecords::Renew(mPlots, mUndoManager);
    return true;
}

// 0x6b527e
bool cTSUserToolGardenPlot::Shutdown()
{
    if (mPlots) {
        mPlots->Shutdown();
        mPlots = nullptr;
    }
    return cTSUserToolGroundCursor::Shutdown();
}

// 0x6b4352
uint32_t cTSUserToolGardenPlot::UnidentifiedSlot15() { return kClassId; }

// 0x6b52bd
void cTSUserToolGardenPlot::UnidentifiedSlot11(uint32_t command)
{
    switch (static_cast<uint16_t>(command)) {
    case toolparts::kCommandCreate: mChosenMode = AreaMode::kCreate; break;
    case toolparts::kCommandDemolish: mChosenMode = AreaMode::kDemolish; break;
    }
    if (!mDragging) ApplyMode();
}

// 0x698134 (folded)
void cTSUserToolGardenPlot::OnActivateTool()
{
    cTSUserToolGroundCursor::OnActivateTool();
    mBox.AddToScene();
}

// 0x6b4237
void cTSUserToolGardenPlot::OnDeactivateTool()
{
    cTSUserToolGroundCursor::OnDeactivateTool();
    if (mPlots) mPlots->Commit();
    mBox.RemoveFromScene();
    toolparts::HideDisplays(this);
}

// 0x6b4019
void cTSUserToolGardenPlot::UnidentifiedSlot50()
{
    mMayStay = false;
    if (mPlots) mPlots->Commit();
    toolparts::HideDisplays(this);
    FinishDrag();
    mBox.Clear();
}

// 0x6968e9 (folded)
void cTSUserToolGardenPlot::UnidentifiedSlot55(GroundCursorPos *pos)
{
    const GroundCursorPos position = toolparts::RoundedPosition(pos);
    PlaceCursorEffect(&position);
}

// 0x6b4612
void cTSUserToolGardenPlot::UnidentifiedSlot56(GroundCursorPos *pos)
{
    const GroundCursorPos position = toolparts::RoundedPosition(pos);
    StartDrag(&position);
    toolparts::SpawnPoof(this, position);
    toolparts::PlayToolSound(ts2_rva_10de5ec);
    ReplaceCursorEffect(IsCreating() ? kCreateCursorActive : kDemolishCursorActive);
}

// 0x6b487b
void cTSUserToolGardenPlot::UnidentifiedSlot57(void *pos)
{
    if (mUnidentified4C) return;
    const auto *const cursor = static_cast<const GroundCursorPos *>(pos);
    toolparts::HideDisplays(this);
    mBox.Clear();
    if (!mMayStay && !mAffordable) ShowErrorTooltip(false);

    const bool creating = IsCreating();
    ReplaceCursorEffect(creating ? kCreateCursor : kDemolishCursor);
    if (mAffordable && mMayStay) {
        mPlots->Commit();
        if (creating) {
            PlacePlots(cursor);
        } else {
            RemovePlots(cursor);
        }
    }
    FinishDrag();

    const GroundCursorPos position = toolparts::RoundedPosition(cursor);
    toolparts::SpawnPoof(this, position);
    if (mMayStay) toolparts::PlayToolSound(ts2_rva_10de5f0);
    PlaceCursorEffect(&position);
}

// 0x6b4698
void cTSUserToolGardenPlot::UnidentifiedSlot58(GroundCursorPos *pos)
{
    if (mUnidentified4C) return;
    const GroundCursorPos position = toolparts::RoundedPosition(pos);
    if (!toolparts::IsSamePlace(position, mLast)) {
        toolparts::PlayToolSound(ts2_rva_10de5f4);
        mLast = position;
    }
    if (toolparts::IsSamePlace(mStart, mLast)) return;
    mMayStay = PreviewArea(&position);
    if (!mMayStay && mPlots) mPlots->Commit();
    PlaceCursorEffect(&position);
}

// 0x6b52e7
void cTSUserToolGardenPlot::ApplyMode()
{
    mMode = mChosenMode;
    if (IsCreating()) {
        ReplaceCursorEffect(mButtonDown ? kCreateCursorActive : kCreateCursor);
    } else {
        ReplaceCursorEffect(mButtonDown ? kDemolishCursorActive : kDemolishCursor);
    }
}

// 0x6b52a5
void cTSUserToolGardenPlot::StartDrag(const GroundCursorPos *position)
{
    mDragging = true;
    mStart = *position;
}

// 0x6b4ca9
bool cTSUserToolGardenPlot::PreviewArea(const GroundCursorPos *position)
{
    const AreaCorners corners = toolparts::CornersOf(mStart, *position);
    mTiles.SetFrom(corners);
    RemoveAllTooltips();
    toolindicators::ShowRectangle(this, static_cast<int32_t>(corners.low.x), static_cast<int32_t>(corners.low.y),
                                  static_cast<int32_t>(corners.high.x), static_cast<int32_t>(corners.high.y), false);

    SnapState report;
    const bool allowed = IsCreating() ? CheckPlacing(&report) : CheckRemoving(&report);
    if (allowed) {
        UpdateCost();
    } else {
        UserToolBuyBuildHelpers::ShowSnapErrors(this, &report, 1);
        if (mTiles.IsSingleCorner()) toolindicators::ShowCost(this, 0);
    }
    mBox.Show(corners, mStart, allowed, mPlotHeight + kBoxAboveGround, kBoxHeight);
    return allowed && mAffordable;
}

// 0x6b45e8
bool cTSUserToolGardenPlot::CheckPlacing(SnapState *)
{
    mPlots->Commit();
    return CanPlacePlots();
}

// 0x6b4423
bool cTSUserToolGardenPlot::CheckRemoving(SnapState *)
{
    mPlots->Commit();
    if (mTiles.HasNoTiles()) return false;
    for (TileBox tiles(mTiles.mFirst, mTiles.Last()); !tiles.Done(); tiles.Next()) {
        if (mAptSubLotToolsDisabled) {
            const GroundCursorPos centre = CentreOf(tiles.Get());
            if (!worldlot::PositionRoomIsListed(&centre.x, &mDisabledObjectIds)) return false;
        }
        // Taken away for the price; the next Commit puts them back.
        if (ifaces::cTSObject *const plot = FindEmptyPlot(tiles.Get())) RemovePlot(plot);
    }
    return true;
}

// 0x6b42c6
void cTSUserToolGardenPlot::FinishDrag()
{
    if (mMayStay) {
        PushUndoable(mPlots.Get());
    } else {
        mPlots->Shutdown();
    }
    undorecords::Renew(mPlots, mUndoManager);
    mDragging = false;
    ApplyMode();
}

// 0x6b4c42
void cTSUserToolGardenPlot::UpdateCost()
{
    int32_t cost = 0;
    if (!IsUndoCostSuppressed()) {
        cost = IsCreating() ? PersonDataOf(mPlotGuid)->GetDefinition()->GetField(kPriceField) * mNewPlots
                            : mPlots->GetTotalCost();
    }
    toolindicators::ShowCost(this, cost);
    mAffordable = UserToolBuyBuildHelpers::CanAfford(cost);
}

// 0x6b4076
bool cTSUserToolGardenPlot::CanPlacePlots()
{
    mNewPlots = 0;
    if (mTiles.HasNoTiles()) return false;

    // One plot is made to ask with; the record takes it back.
    mPlots->Commit();
    mPlots->CreateObject(mPlotGuid);
    const cRZAutoRefCount<ifaces::cTSObject> plot(mPlots->mObject.Get());
    for (TileBox tiles(mTiles.mFirst, mTiles.Last()); !tiles.Done(); tiles.Next()) {
        if (FindPlot(tiles.Get())) continue;
        const GroundCursorPos centre = CentreOf(tiles.Get());
        if (!plot || !MayStandAt(plot.Get(), centre)) return false;
        if (mAptSubLotToolsDisabled && !worldlot::PositionRoomIsListed(&centre.x, &mDisabledObjectIds)) return false;
        ++mNewPlots;
    }
    return true;
}

// 0x6b49b9
bool cTSUserToolGardenPlot::PlacePlots(const GroundCursorPos *position)
{
    const AreaCorners corners = toolparts::CornersOf(mStart, toolparts::RoundedPosition(position));
    WorldCell first, last;
    worldmath::PositionToTile(&first.x, &corners.low.x);
    worldmath::PositionToTile(&last.x, &corners.high.x);

    for (TileBox tiles(first, last); !tiles.Done(); tiles.Next()) {
        const WorldCell cell = tiles.Get();
        // The area ends before its high corner's column and row.
        if (static_cast<float>(cell.x) == corners.high.x || static_cast<float>(cell.y) == corners.high.y) continue;

        ObjectRecordRef record;
        undorecords::Renew(record, mUndoManager);
        if (!record || !record->CreateObject(mPlotGuid)) continue;
        ifaces::cTSObject *const plot = record->mObject.Get();
        const GroundCursorPos centre = CentreOf(cell);
        int32_t facing = 0;
        if (MayStandAt(plot, centre) && record->TurnObject(&facing) &&
            record->PlaceAt(&centre, static_cast<float>(cell.level))) {
            UserToolBuyBuildHelpers::AddPreChild(mPlots.Get(), record.Get());
            ShowPlotEffect(objecttool::kPlacementEffect, plot, centre);
        } else {
            record->DeleteObject();
            record->Shutdown();
        }
    }
    return true;
}

// 0x6b50c4
bool cTSUserToolGardenPlot::RemovePlots(const GroundCursorPos *)
{
    if (mTiles.HasNoTiles()) return false;
    for (TileBox tiles(mTiles.mFirst, mTiles.Last()); !tiles.Done(); tiles.Next()) {
        ifaces::cTSObject *const plot = FindEmptyPlot(tiles.Get());
        if (!plot) continue;
        RemovePlot(plot);
        ShowPlotEffect(objecttool::kDeletionEffect, plot, CentreOf(tiles.Get()));
    }
    return true;
}

// 0x6b4358
ifaces::cTSObject *cTSUserToolGardenPlot::FindPlot(WorldCell cell)
{
    const WorldTile tile = TileOf(cell);
    const int32_t count = worldsvc::GetWorldDB()->CountObjects(&tile);
    for (int32_t index = 0; index < count; ++index) {
        auto *const object = static_cast<ifaces::cTSObject *>(worldobjects::TileObject(index, &tile, 1));
        if (object->GetObjectInfo()->GetDataId() == mPlotGuid) return object;
    }
    return nullptr;
}

ifaces::cTSObject *cTSUserToolGardenPlot::FindEmptyPlot(const WorldCell &cell)
{
    ifaces::cTSObject *const plot = FindPlot(cell);
    if (!plot) return nullptr;
    const auto slots = static_cast<int32_t>(plot->GetSlotCount());
    for (int32_t slot = 0; slot < slots; ++slot) {
        if (plot->GetSlotObject(slot)) return nullptr;
    }
    return IsAnimated(plot) ? nullptr : plot;
}

void cTSUserToolGardenPlot::RemovePlot(ifaces::cTSObject *plot)
{
    ObjectRecordRef record;
    undorecords::Renew(record, mUndoManager);
    record->PickUpObject(plot);
    record->DeleteObject();
    UserToolBuyBuildHelpers::AddPreChild(mPlots.Get(), record.Get());
}
