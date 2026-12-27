// What the floor pattern tool does to the lot (src/ts/cTSUserToolFloorPatternLaying.h). Built for size, as the original is.
#include "ts/cTSUserToolFloorPatternLaying.h"

#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters2.h"
#include "simantics/SimGeometry.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSProductBuildStructures.h"
#include "ts/cTSCatalog.h"
#include "ui/cTSMainToolbar.h"
#include "world/FloorElevationRules.h"
#include "world/FloorLayingRules.h"
#include "world/TileCorners.h"
#include "world/WorldLotQueries.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/cPartitionManager.h"

#include <algorithm>
#include <cstring>
#include <vector>

using nTSWorld::cIPartitionManager;
using ObjectPlacement::SnapErrorReport;
using worldmath::TileQuadrant;

namespace floorlaying {

namespace {

constexpr int8_t kQuarters[] = {1, 2, 4, 8};
constexpr int32_t kNoRoomFault = 0x58; // one floor to lay in no room at all
constexpr int32_t kRoomKind = 2;       // of the partitions' three kinds of room, the one the floor tools use
constexpr uint32_t kNoDeckFoundation = 0xffffffff;

constexpr uint32_t kLevellingChecks = floorelevation::kTilesInLot | floorelevation::kHeightRange | floorelevation::kFloors |
                                      floorelevation::kLevelAbove | floorelevation::kLevelBelow | floorelevation::kObjects |
                                      floorelevation::kFlatWalls | floorelevation::kDeckFoundations |
                                      floorelevation::kSteepFences | floorelevation::kAwnings;

cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

bool IsEmpty(cIWorldDB *world, const WorldName &pattern) { return SameName(pattern, world->GetEmptyPatternName()); }

WorldTile QuarterOf(const WorldTile &tile, int8_t quarter) { return {tile.x, tile.y, tile.level, quarter}; }

TileQuadrant QuadrantOf(const WorldTile &tile)
{
    return {tile.x, tile.y, tile.level, static_cast<uint8_t>(tile.segments)};
}

// The room around the middle of the quarter.
int16_t RoomAt(cIPartitionManager *partitions, const WorldTile &quarter)
{
    const TileQuadrant quadrant = QuadrantOf(quarter);
    float centre[3];
    worldmath::QuadrantCentre(centre, &quadrant);
    return partitions->GetRoomAtPosition(centre, kRoomKind, true);
}

// ---- floors of decks and foundations ----

// Key 4 is the stage, and key 5 counts as a pool in the world's code; a floor over one does not come back as its
// (0x798825).
bool GivesFloorAbove(uint32_t deckFoundation)
{
    return deckFoundation != kNoDeckFoundation && deckFoundation != 4 && deckFoundation != 5;
}

// The product whose floor pattern shows when the quarter's own is taken: that of the deck or foundation on the quarter if
// it is a pool or a stage, else that of the one below. Null for none.
cITSProductDeckFoundation *ProductUnderFloor(uint32_t onQuarter, uint32_t below)
{
    cITSCatalog *const catalog = TSGlobals()->GetCatalog();
    if (onQuarter != kNoDeckFoundation) {
        auto *const product = static_cast<cITSProductDeckFoundation *>(catalog->FindDeckFoundationByKey(onQuarter));
        if (product && (product->GetKind() == DeckKind::Pool || product->GetKind() == DeckKind::Stage)) return product;
    }
    return static_cast<cITSProductDeckFoundation *>(catalog->FindDeckFoundationByKey(below));
}

void TakeFloor(cIWorldDB *world, const WorldName *emptyPattern, const WorldTile &quarter,
               cTSUserToolUndoableFloorPattern *record)
{
    const WorldTile quarterBelow = worldmath::Above(quarter, -1);
    const uint32_t deckFoundation = world->GetDeckFoundation(&quarter);
    const uint32_t below = world->IsInside(&quarterBelow) ? world->GetDeckFoundation(&quarterBelow) : kNoDeckFoundation;
    if (GivesFloorAbove(below) || deckFoundation != kNoDeckFoundation) {
        if (cITSProductDeckFoundation *const product = ProductUnderFloor(deckFoundation, below)) {
            const WorldName pattern{product->GetFloorPatternName()};
            ReplaceFloor(record, &quarter, &pattern);
            return;
        }
    }
    record->ReplaceBothSides(&quarter, emptyPattern);
}

// ---- rooms ----

// Lays one pattern in place of another in a room, quarter by quarter.
struct RoomPattern {
    // The quarter has the pattern that is replaced.
    bool IsOn(const WorldTile &quarter) const { return SameName(PatternOf(quarter), mBefore); }

    WorldName PatternOf(const WorldTile &quarter) const
    {
        return mOnFloor ? mWorld->GetFloorPatternName(&quarter) : mWorld->GetFloorPatternNameB(&quarter);
    }
    bool DoRulesAllow(const WorldTile &quarter) const
    {
        return mTakes ? floorrules::CanTakeFloor(&quarter, nullptr, mTool)
                      : floorrules::CanLayFloor(&quarter, nullptr, mTool, mOnFloor);
    }
    void Lay(const WorldTile &quarter) const
    {
        if (mOnFloor) LayFloor(mPattern, &quarter, mRecord);
        else LayCeiling(mPattern, &quarter, mRecord);
    }

    cIWorldDB *mWorld;
    const WorldName *mPattern;
    WorldName mBefore;
    cTSUserToolUndoableFloorPattern *mRecord;
    const cTSUserToolBuyBuild *mTool;
    bool mOnFloor;
    bool mTakes;
    bool mReplaces; // one floor for another: that needs no rules but the lot's own
};

void FillWholeRoom(const RoomPattern &filling, cIPartitionManager *partitions, int16_t room, int32_t level)
{
    cIWorldDB *const world = filling.mWorld;
    nTSWorld::QuadrantList tiles;
    partitions->GetTiles(room, &tiles, kRoomKind);
    for (const TileQuadrant &tile : tiles) {
        const int32_t floorLevel = filling.mOnFloor ? tile.level : tile.level + 1;
        if (floorLevel != level) continue;
        for (const int8_t segment : kQuarters) {
            if (!(tile.quadrant & segment)) continue;
            const WorldTile quarter{tile.x, tile.y, floorLevel, segment};
            if (!filling.IsOn(quarter)) continue;
            const bool free = filling.mReplaces && world->IsInside(&quarter) && !world->GetByteTile(&quarter);
            if (free || filling.DoRulesAllow(quarter)) filling.Lay(quarter);
        }
    }
}

void FillConnected(const RoomPattern &filling, cIPartitionManager *partitions, int16_t room, const WorldTile &start)
{
    constexpr size_t kUsualDepth = 100;
    constexpr uint32_t kSteps = 3; // from a quarter to the two beside it on its tile and to the one across the tile's edge

    cIWorldDB *const world = filling.mWorld;
    std::vector<WorldTile> pending;
    pending.reserve(kUsualDepth);
    pending.push_back(start);
    const int32_t width = world->GetWidth();
    const int32_t height = world->GetHeight();
    std::vector<bool> seen(size_t(width * height) * std::size(kQuarters));

    while (!pending.empty()) {
        const WorldTile quarter = pending.back();
        pending.pop_back();
        const bool free = filling.mReplaces && world->IsInside(&quarter) &&
                          !(filling.mOnFloor && world->GetByteTile(&quarter));
        if (free || filling.DoRulesAllow(quarter)) filling.Lay(quarter);

        seen[QuarterIndex(&quarter, height)] = true;
        const TileQuadrant from = QuadrantOf(quarter);
        for (uint32_t step = 0; step < kSteps; ++step) {
            TileQuadrant to;
            worldmath::StepQuadrantTile(&to, &from, step);
            const WorldTile next{to.x, to.y, to.level, static_cast<int8_t>(to.quadrant)};
            const int32_t index = QuarterIndex(&next, height);
            if (seen[index]) continue;
            seen[index] = true;
            const int16_t nextRoom = RoomAt(partitions, filling.mOnFloor ? next : worldmath::Above(next, -1));
            if (nextRoom == room && filling.IsOn(next)) pending.push_back(next);
        }
    }
}

// ---- the ground ----

void LevelCorner(cTSUserToolUndoableFloorElevation *record, const WorldTile &corner, float elevation)
{
    if (floorelevation::CanSetElevation(&corner, elevation, kLevellingChecks, nullptr))
        record->MoveCorner(&corner, elevation, true, 0);
}

} // namespace

bool SameName(const WorldName &a, const WorldName &b)
{
    if (!a.text || !b.text) return a.text == b.text;
    return _stricmp(a.text, b.text) == 0;
}

// ---- laying ----

// 0x798825
void __cdecl LayFloor(const WorldName *pattern, const WorldTile *tile, cTSUserToolUndoableFloorPattern *record)
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    if (!IsEmpty(world, *pattern)) {
        record->LayFloor(tile, pattern);
        return;
    }
    for (const int8_t quarter : kQuarters) {
        if (tile->segments & quarter) TakeFloor(world, pattern, QuarterOf(*tile, quarter), record);
    }
}

// 0x79879c
void __cdecl LayCeiling(const WorldName *pattern, const WorldTile *tile, cTSUserToolUndoableFloorPattern *record)
{
    if (IsEmpty(worldsvc::GetWorldDB(), *pattern)) LayFloor(pattern, tile, record);
    else PayForCeiling(record, tile, pattern);
}

// 0x799219
bool __cdecl TryLayFloor(const WorldName *pattern, const WorldTile *tile, cTSUserToolUndoableFloorPattern *record,
                         SnapState *report, const cTSUserToolBuyBuild *tool)
{
    const bool allowed = IsEmpty(worldsvc::GetWorldDB(), *pattern) ? floorrules::CanTakeFloor(tile, report, tool)
                                                                   : floorrules::CanLayFloor(tile, report, tool, true);
    if (allowed) LayFloor(pattern, tile, record);
    return allowed;
}

// 0x79919c
bool __cdecl TryLayCeiling(const WorldName *pattern, const WorldTile *tile, cTSUserToolUndoableFloorPattern *record,
                           SnapState *report, const cTSUserToolBuyBuild *tool)
{
    if (IsEmpty(worldsvc::GetWorldDB(), *pattern)) return TryLayFloor(pattern, tile, record, report, tool);
    if (!floorrules::CanLayFloor(tile, report, tool, false)) return false;
    LayCeiling(pattern, tile, record);
    return true;
}

// 0x799296
bool __cdecl FillRoom(const WorldName *pattern, const WorldTile *tile, bool connectedOnly,
                      cTSUserToolUndoableFloorPattern *record, SnapState *report, const cTSUserToolBuyBuild *tool,
                      bool onFloor)
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    const bool takes = IsEmpty(world, *pattern);
    const TileQuadrant place = QuadrantOf(*tile);
    const auto refuse = [&](int32_t fault) {
        if (report) report->Add(SnapErrorReport(fault, ObjectPlacement::kOnGround, place));
        return false;
    };

    if (!world->IsInside(tile) || (onFloor && world->GetByteTile(tile))) return refuse(floorrules::kTileLocked);
    // The tile that is in the room: a ceiling is the underside of the floor above it.
    const WorldTile inRoom = onFloor ? *tile : worldmath::Above(*tile, -1);
    if (tool && tool->mAptSubLotToolsDisabled) {
        const TileQuadrant roomTile = QuadrantOf(inRoom);
        if (takes || !worldlot::TileRoomIsListed(&roomTile, &tool->mDisabledObjectIds))
            return refuse(floorrules::kTileLocked);
    }

    cIPartitionManager *const partitions = world->GetPartitions();
    WorldTile start = *tile;
    const auto *const first = std::find_if(std::begin(kQuarters), std::end(kQuarters),
                                           [tile](int8_t quarter) { return (tile->segments & quarter) != 0; });
    if (first != std::end(kQuarters)) start.segments = *first;

    RoomPattern filling{world, pattern, {}, record, tool, onFloor, takes, false};
    filling.mBefore = filling.PatternOf(start);
    if (SameName(filling.mBefore, *pattern)) return false;
    const int16_t room = RoomAt(partitions, inRoom);
    if (!IsEmpty(world, filling.mBefore)) filling.mReplaces = !takes;
    else if (room == 0) return refuse(kNoRoomFault);

    if (connectedOnly) FillConnected(filling, partitions, room, start);
    else FillWholeRoom(filling, partitions, room, tile->level);
    return true;
}

// 0x7989e3
int32_t __cdecl QuarterIndex(const WorldTile *quarter, int32_t height)
{
    int32_t place = 0; // of the quarter on its tile
    switch (quarter->segments) {
    case 1: place = 1; break;
    case 2: place = 0; break;
    case 4: place = 3; break;
    case 8: place = 2; break;
    }
    return place + (quarter->x * height + quarter->y) * 4;
}

// ---- the ground ----

// 0x684e81
void __cdecl CornersAround(const WorldCell *from, const WorldCell *to, int32_t margin, WorldCell *outFrom,
                           WorldCell *outTo)
{
    // A tile's first corner has its own coordinates; the opposite one is one further.
    const auto widen = [margin](int32_t &a, int32_t &b) {
        int32_t &low = b < a ? b : a;
        int32_t &high = b < a ? a : b;
        low -= margin;
        high += margin + 1;
    };
    *outFrom = *from;
    *outTo = *to;
    widen(outFrom->x, outTo->x);
    widen(outFrom->y, outTo->y);
}

// 0x68513c
void __cdecl LevelCorners(cTSUserToolUndoableFloorElevation *record, const WorldCell *from, const WorldCell *to,
                          float elevation)
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    const int32_t maxX = std::max(from->x, to->x);
    const int32_t maxY = std::max(from->y, to->y);
    for (int32_t x = std::min(from->x, to->x); x <= maxX; ++x) {
        for (int32_t y = std::min(from->y, to->y); y <= maxY; ++y) {
            const WorldTile corner{x, y, from->level};
            if (!world->IsAboveGround(&corner)) LevelCorner(record, corner, elevation);
        }
    }
}

// 0x685249
void __cdecl LevelRoom(cTSUserToolUndoableFloorElevation *record, const WorldCell *tile, float elevation)
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    cIPartitionManager *const partitions = world->GetPartitions();
    float centre[3];
    simgeom::TileCentre(centre, &tile->x);
    const int16_t room = partitions->GetRoomAtPosition(centre, kRoomKind, true);
    if (room == 0) return;

    nTSWorld::QuadrantList tiles;
    partitions->GetTiles(room, &tiles, kRoomKind);
    for (const TileQuadrant &roomTile : tiles) {
        const WorldTile floor{roomTile.x, roomTile.y, roomTile.level, static_cast<int8_t>(roomTile.quadrant)};
        // ORIGINAL-BUG: the answer is not used, so that a tile that cannot be levelled as a whole is levelled in part
        // (0x685249).
        CanLevelTile(&floor, elevation);
        for (const WorldTile &corner : worldmath::CornersOf(floor)) {
            if (world->IsAboveGround(&corner) || world->GetElevation(&corner) == elevation) continue;
            LevelCorner(record, corner, elevation);
        }
    }
}

// 0x6853cb
bool __cdecl CanLevelTile(const WorldTile *tile, float elevation)
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    for (const WorldTile &corner : worldmath::CornersOf(*tile)) {
        if (world->GetElevation(&corner) == elevation) continue;
        if (!floorelevation::CanSetElevation(&corner, elevation, kLevellingChecks, nullptr)) return false;
    }
    return true;
}

// ---- the mouse ----

// 0x6859be
WorldTile *__cdecl TileUnder(WorldTile *out, const GroundCursorPos *position, cIWorldDB *world, bool onCeiling)
{
    constexpr uint32_t kDiagonal = 0x10; // for the partitions: a wall between the tile's corners, not on an edge
    constexpr int8_t kHalves[] = {3, 0xc};
    constexpr int8_t kOtherHalves[] = {9, 6};

    TileQuadrant under;
    worldmath::PositionToTileQuadrant(&under, &position->x);
    *out = {under.x, under.y, under.level, static_cast<int8_t>(under.quadrant)};

    const worlditer::TileCoord inRoom{under.x, under.y, onCeiling ? under.level - 1 : under.level};
    cIPartitionManager *const partitions = world->GetPartitions();
    if (partitions->WallOnDiagonal(&inRoom) || partitions->FenceOnDiagonal(&inRoom)) {
        const worlditer::TileCoordBit diagonal{inRoom.x, inRoom.y, inRoom.level, kDiagonal};
        const bool other = partitions->WallOnCellEdge(&diagonal) || partitions->FenceOnCellEdge(&diagonal);
        for (const int8_t half : other ? kOtherHalves : kHalves) {
            if (!(under.quadrant & half)) continue;
            out->segments = half;
            break;
        }
        return out;
    }

    const bool onStage = worldlot::AnyQuadrantIsDeckFoundationKind4(&under);
    const WorldTile support = onStage ? *out : worldmath::Above(*out, -1);
    int8_t segments = 0;
    if (support.level < world->GetMinLevel()) {
        segments = 0xf;
    } else {
        const uint32_t deckFoundation = world->GetDeckFoundation(&support);
        for (const int8_t quarter : kQuarters) {
            const WorldTile part = QuarterOf(support, quarter);
            if (world->GetDeckFoundation(&part) == deckFoundation) segments = static_cast<int8_t>(segments | quarter);
        }
    }
    if (!Toolbar()->UnidentifiedAC()) out->segments = segments;
    return out;
}

// ---- the record's own ----

// 0x6b7c36
int32_t CountQuarters(const cTSUserToolUndoableFloorPattern *record) { return static_cast<int32_t>(record->mChanges.size()); }

// 0x6b7c43
void ReapplyChanges(cTSUserToolUndoableFloorPattern *record)
{
    cIWorldDB *const world = record->mWorldDB;
    for (cTSUserToolUndoableFloorPattern::Change &change : record->mChanges) {
        const WorldTile *const quarter = &change.mQuarter;
        if (change.mOnFloor) {
            change.mRotationBefore = static_cast<uint16_t>(world->GetFloorRotation(quarter));
            change.mBefore = world->GetFloorPatternName(quarter);
            record->ApplyFloor(quarter, &change.mAfter, change.mRotationAfter);
        } else {
            change.mRotationBefore = static_cast<uint16_t>(world->GetFloorRotationB(quarter));
            change.mBefore = world->GetFloorPatternNameB(quarter);
            record->ApplyCeiling(quarter, &change.mAfter, change.mRotationAfter);
        }
    }
}

// 0x6b7d82
void ReplaceFloor(cTSUserToolUndoableFloorPattern *record, const WorldTile *tile, const WorldName *pattern)
{
    record->SetFloor(tile, pattern, cTSUserToolUndoableFloorPattern::kUnidentified2, false);
}

// 0x6b7d18
void PayForCeiling(cTSUserToolUndoableFloorPattern *record, const WorldTile *tile, const WorldName *pattern)
{
    record->SetCeiling(tile, pattern, cTSUserToolUndoableFloorPattern::kPay, false);
}

// ---- hook entry points ----

int32_t __fastcall Adapters::CountQuarters(const cTSUserToolUndoableFloorPattern *record, void *)
{
    return floorlaying::CountQuarters(record);
}

} // namespace floorlaying
