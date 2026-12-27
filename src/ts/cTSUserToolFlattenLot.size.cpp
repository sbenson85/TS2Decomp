// The button that flattens the lot (src/ts/cTSUserToolFlattenLot.h). Built for size, as the original is.
#include "ts/cTSUserToolFlattenLot.h"

#include "ts/BuildToolParts.h"
#include "ts/UndoRecords.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cTSUserToolUndoableFloorElevation.h"
#include "ts/cTSUserToolWallFloorIndicators.h"
#include "world/FloorElevationRules.h"
#include "world/WorldIterators.h"
#include "world/WorldService.h"

using nTSWorld::WorldTile;

namespace {

constexpr float kStreetHeight = 0.0f;

constexpr uint32_t kChecks = floorelevation::kTilesInLot | floorelevation::kHeightRange | floorelevation::kFloors |
                             floorelevation::kLevelAbove | floorelevation::kLevelBelow | floorelevation::kObjects |
                             floorelevation::kFlatWalls | floorelevation::kDeckFoundations |
                             floorelevation::kSteepFences | floorelevation::kAwnings;
static_assert(kChecks == 0x2bb7);

} // namespace

// 0x6aba8d
cTSUserToolFlattenLot::cTSUserToolFlattenLot() : mPricePerLevel(0) {}

// 0x6abaa9
cTSUserToolFlattenLot::~cTSUserToolFlattenLot() noexcept = default;

// 0x6abcdf
cIGZUnknown *__cdecl cTSUserToolFlattenLot::Create() { return new cTSUserToolFlattenLot; }

// 0x6abd11
uint32_t cTSUserToolFlattenLot::UnidentifiedSlot15() { return kClassId; }

// 0x6abd17
bool cTSUserToolFlattenLot::Init(uint32_t a1)
{
    cTSUserToolBuyBuild::Init(a1);
    if (IsUndoCostSuppressed())
        mPricePerLevel = 0;
    else
        buildtools::TakeLevellingPrice(&mPricePerLevel);
    toolindicators::HideCost(this);

    nTSWorld::cIWorldDB *const world = worldsvc::GetWorldDB();
    const Tile first{world->GetMinX(), world->GetMinY(), 0};
    const Tile last{world->GetMaxX(), world->GetMaxY(), 0};
    if (UserToolBuyBuildHelpers::CanAfford(CostOf(first, last))) {
        Flatten();
        buildtools::PlaySoundKey(ts2_rva_10de650);
    } else {
        ShowErrorTooltip(true);
    }
    return true;
}

// 0x6abe22
bool __cdecl cTSUserToolFlattenLot::CanFlatten(const WorldTile &corner, float height, float *current)
{
    *current = worldsvc::GetWorldDB()->GetElevation(&corner);
    return *current == height || floorelevation::CanSetElevation(&corner, height, kChecks, nullptr);
}

// 0x6abe79
int32_t cTSUserToolFlattenLot::CostOfCorner(const WorldTile &corner)
{
    return buildtools::CostOfHeight(kStreetHeight - mWorldDB->GetElevation(&corner), mWorldDB->GetLevelHeight(),
                                    mPricePerLevel);
}

// 0x6abad3
int32_t cTSUserToolFlattenLot::CostOf(const Tile &from, const Tile &to)
{
    int32_t cost = 0;
    buildtools::ForEachCorner(from, to, [&](const WorldTile &corner) {
        float current = 0.0f;
        if (CanFlatten(corner, kStreetHeight, &current)) cost += CostOfCorner(corner);
    });
    return cost;
}

// 0x6abb90
void cTSUserToolFlattenLot::Flatten()
{
    cRZAutoRefCount<cTSUserToolUndoableFloorElevation> record;
    undorecords::Renew(record, mUndoManager);

    bool changed = false;
    worlditer::TileBoxIterator corners;
    for (corners.ConstructLevelCorners(0, worldsvc::GetWorldDB()); !corners.Done(); corners.Next()) {
        const WorldTile corner{corners.cur.x, corners.cur.y, corners.cur.level};
        float current = 0.0f;
        if (!CanFlatten(corner, kStreetHeight, &current) || current == kStreetHeight) continue;
        if (!floorelevation::CanSetElevation(&corner, kStreetHeight, kChecks, nullptr)) continue; // asked again
        record->MoveCorner(&corner, kStreetHeight, true, CostOfCorner(corner));
        changed = true;
    }
    if (changed)
        PushUndoable(record.Get());
    else
        record->Shutdown();
}
