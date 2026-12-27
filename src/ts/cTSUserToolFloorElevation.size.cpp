// The tools that raise and lower the floor (src/ts/cTSUserToolFloorElevation.h). Built for size, as the original is.
#include "ts/cTSUserToolFloorElevation.h"

#include "ts/UndoRecords.h"
#include "world/DeckFoundationHelpers.h"
#include "world/FloorElevationRules.h"

using nTSWorld::WorldTile;
using ObjectPlacement::SnapState;

namespace {

constexpr uint32_t kChecks = floorelevation::kTilesInLot | floorelevation::kHeightRange | floorelevation::kFloors |
                             floorelevation::kLevelAbove | floorelevation::kLevelBelow |
                             floorelevation::kStructuresNearby | floorelevation::kObjects | floorelevation::kFlatWalls |
                             floorelevation::kDeckFoundations | floorelevation::kSteepFences | floorelevation::kAwnings;
static_assert(kChecks == 0x2bf7);

} // namespace

// 0x79baa3
cTSUserToolFloorElevation::cTSUserToolFloorElevation() : mChanged(false), mMovesLevelsAbove(true) {}

// 0x79bad8
cTSUserToolFloorElevation::~cTSUserToolFloorElevation() noexcept = default;

// 0x79bb49
bool cTSUserToolFloorElevation::Init(uint32_t a1)
{
    cTSUserToolGroundCursor::Init(a1);
    if (!mRecord) undorecords::Renew(mRecord, mUndoManager);
    return true;
}

// 0x79bbf9
bool cTSUserToolFloorElevation::Shutdown()
{
    if (mRecord) {
        mRecord->Shutdown();
        mRecord = nullptr;
    }
    return cTSUserToolGroundCursor::Shutdown();
}

// 0x79bb33
void cTSUserToolFloorElevation::OnDeactivateTool()
{
    cTSUserToolGroundCursor::OnDeactivateTool();
    if (mRecord) mRecord->Commit();
}

// 0x79bbae
void cTSUserToolFloorElevation::UnidentifiedSlot57(void *)
{
    if (!mRecord || !mChanged) return;
    PushUndoable(mRecord.Get());
    undorecords::Renew(mRecord, mUndoManager);
    mChanged = false;
}

// 0x79bb89
bool cTSUserToolFloorElevation::AllowsElevation(const WorldTile *corner, float elevation, SnapState *report)
{
    return floorelevation::CanSetElevation(corner, elevation, kChecks, report);
}

// 0x79bc1c
bool cTSUserToolFloorElevation::ChangeCorner(const WorldTile *corner, float elevation, int32_t cost, SnapState *report)
{
    if (!AllowsElevation(corner, elevation, report)) return false;
    if (mMovesLevelsAbove)
        mRecord->MoveCorner(corner, elevation, false, cost);
    else
        deckfoundation::AdjustCorner(mRecord.Get(), corner, elevation, cost);
    mChanged = true;
    return true;
}
