// The curved pool tool (src/ts/cTSUserToolCurvedPool.h). Built for size, as the original is.
#include "ts/cTSUserToolCurvedPool.h"

#include "compgeom/CompGeom.h"
#include "game/owned.h"
#include "gz/cHitTrackPlayerServices.h" // GetCachedSoundSystem
#include "gz/cIGZMessage2Standard.h"
#include "rz/cIGZVariant.h"
#include "ts/UndoRecords.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cTSUserToolUndoableCurvedPool.h"
#include "world/DeckFoundationHelpers.h"
#include "world/RoofHelpers.h"
#include "world/WorldService.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"
#include "world/cWorldCurvedPool.h"

#include <cmath>

TS2_OWNED_STATIC(uint32_t, 10de60c); // ui_build_pool_mup (.bss, filled by src/app/StaticInit.cpp)

using deckfoundation::Faults;
using nTSWorld::WorldTile;

namespace {

constexpr uint32_t kMessageTurn = 0xacb3a629; // data 1: below 0 one way, else the other
constexpr uint32_t kMessageDelete = 0xecb3fb43;

constexpr uint32_t kCommandBuild = 1;
constexpr uint32_t kCommandRemove = 2;

constexpr uint32_t kPlaceCursor = 0x1a;
constexpr uint32_t kTurnCursor = 0x1b;

constexpr char kFineEffect[] = "curvedPoolShapeCursor";
constexpr char kFaultyEffect[] = "curvedPoolShapeCursorInvalid";
constexpr char kRemoveEffect[] = "wallDrawDemolishActive";

constexpr int32_t kPrice = 300;
constexpr uint32_t kDirections = 8; // the even ones are used
constexpr int32_t kPoolLevel = -1;
constexpr uint32_t kPlaySoundEvent = 1; // cIGZSndSys::PostEvent

constexpr float kQuarterTurn = 1.5707964f;
constexpr float kFullTurn = 6.2831855f;

void PlayPoolSound()
{
    if (cIGZSndSys *const sound = GetCachedSoundSystem()) sound->PostEvent(kPlaySoundEvent, ts2_rva_10de60c, 0, 0, 0);
}

struct Quaternion {
    float x, y, z, w;
};

Quaternion RotationOf(uint32_t direction)
{
    const double half = roofplacement::AngleOf(static_cast<int32_t>(direction)) * 0.5f;
    return {0.0f, 0.0f, static_cast<float>(std::sin(half)), static_cast<float>(std::cos(half))};
}

nTSWorld::LayerVertex VertexAt(const GroundCursorPos &position) { return {position.x, position.y, position.level}; }

} // namespace

// ==== the class ====

// 0x6a895d
cTSUserToolCurvedPool::cTSUserToolCurvedPool() = default;

// 0x6a89b5
cTSUserToolCurvedPool::~cTSUserToolCurvedPool() noexcept = default;

// 0x6a964d
cIGZUnknown *__cdecl cTSUserToolCurvedPool::Create() { return new cTSUserToolCurvedPool; }

// 0x6a9688
bool cTSUserToolCurvedPool::Init(uint32_t argument)
{
    cTSUserToolGroundCursor::Init(argument);
    UserToolBuyBuildHelpers::EnableToolShortcuts(this, true);
    mProduct = *reinterpret_cast<cIGZVariant *>(argument)->AsUint32Ref();
    if (!mDeckRecord) undorecords::Renew(mDeckRecord, mUndoManager);
    return true;
}

// 0x6a9ebe
bool cTSUserToolCurvedPool::Shutdown()
{
    if (mDeckRecord) {
        mDeckRecord->Shutdown();
        mDeckRecord = nullptr;
    }
    return cTSUserToolGroundCursor::Shutdown();
}

// 0x6a96e4
uint32_t cTSUserToolCurvedPool::UnidentifiedSlot10(uint32_t message, uint32_t isHandled)
{
    if (static_cast<uint8_t>(isHandled)) return true;
    if (!message) return false;
    auto *const sent = reinterpret_cast<cIGZMessage2Standard *>(message);
    switch (sent->GetType()) {
    case kMessageTurn: {
        mDirection = (mDirection + (static_cast<int32_t>(sent->GetData1()) < 0 ? 6 : 2)) % kDirections;
        // ORIGINAL-BUG: 0x6a9844 does not ask for the mode: while removing, a turn brings the building cursor back.
        UpdateMayBuild();
        fx::Vector3 ground;
        worldmath::WithGroundHeight(&ground.x, &mCentre.x);
        SetCursorEffectPosition(&ground);
        const Quaternion rotation = RotationOf(mDirection);
        SetCursorEffectRotation(&rotation.x);
        return true;
    }
    case kMessageDelete: UnidentifiedSlot50(); return true;
    default: return cTSUserToolGroundCursor::UnidentifiedSlot10(message, false);
    }
}

// 0x6a9ee5
void cTSUserToolCurvedPool::UnidentifiedSlot11(uint32_t command)
{
    switch (static_cast<uint16_t>(command)) {
    case kCommandBuild: {
        mMode = Mode::kBuild;
        // The cursor has not been on the lot while the centre is where the constructor put it.
        const bool isUnset = mCentre.level == 0 && nGZCompGeom::NearlyEqual(mCentre.x, -1.0f) &&
                             nGZCompGeom::NearlyEqual(mCentre.y, -1.0f);
        if (!isUnset) ReplaceCursorEffect(mMayBuild ? kFineEffect : kFaultyEffect);
        break;
    }
    case kCommandRemove:
        mMode = Mode::kRemove;
        ReplaceCursorEffect(kRemoveEffect);
        break;
    }
}

// 0x6a9682
uint32_t cTSUserToolCurvedPool::UnidentifiedSlot15() { return kClassId; }

// 0x6a93d8
void cTSUserToolCurvedPool::OnDeactivateTool()
{
    cTSUserToolGroundCursor::OnDeactivateTool();
    if (mDeckRecord) mDeckRecord->Commit();
}

// 0x6a8a16
void cTSUserToolCurvedPool::UnidentifiedSlot50()
{
    cTSUserToolGroundCursor::UnidentifiedSlot50();
    UserToolBuyBuildHelpers::EnableToolShortcuts(this, false);
}

// 0x6a9c8a
void cTSUserToolCurvedPool::UnidentifiedSlot55(GroundCursorPos *pos)
{
    worldmath::RoundPositionDown(&mCentre.x, &pos->x);
    SetCursor(kPlaceCursor);
    ShowMode();
    MoveCursorEffect();
}

// 0x6a9b96
void cTSUserToolCurvedPool::UnidentifiedSlot56(GroundCursorPos *)
{
    UserToolBuyBuildHelpers::EnsureLevel(this, kPoolLevel);
}

// 0x6a9cf3
void cTSUserToolCurvedPool::UnidentifiedSlot57(void *)
{
    RemoveAllTooltips();
    if (mMode != Mode::kBuild) {
        PlayPoolSound();
        Remove(&mCentre);
    } else if (IsUndoCostSuppressed() || UserToolBuyBuildHelpers::CanAfford(kPrice)) {
        PlayPoolSound();
        Build();
    } else {
        ShowErrorTooltip(false);
    }
    SetCursor(kPlaceCursor);
    undorecords::Renew(mDeckRecord, mUndoManager);
}

// 0x6a9ba0
void cTSUserToolCurvedPool::UnidentifiedSlot58(GroundCursorPos *pos)
{
    // The round side turns to the cursor.
    const double dx = pos->x - mCentre.x;
    const double dy = pos->y - mCentre.y;
    const float angle = static_cast<float>(std::atan2(dy, dx));
    const long quarters = std::lrint((angle - kQuarterTurn) / kFullTurn * 4.0f);
    mDirection = static_cast<uint32_t>(quarters & 3) * 2;
    SetCursor(kTurnCursor);
    ShowMode();
    MoveCursorEffect();
}

// 0x6aacfe
void cTSUserToolCurvedPool::MoveCursorEffect()
{
    PlaceCursorEffect(&mCentre);
    const Quaternion rotation = RotationOf(mDirection);
    SetCursorEffectRotation(&rotation.x);
}

void cTSUserToolCurvedPool::UpdateMayBuild()
{
    mMayBuild = CanBuild();
    ReplaceCursorEffect(mMayBuild ? kFineEffect : kFaultyEffect);
}

void cTSUserToolCurvedPool::ShowMode()
{
    if (mMode == Mode::kBuild) {
        UpdateMayBuild();
    } else {
        ReplaceCursorEffect(kRemoveEffect);
    }
}

// ==== building and removing ====

void cTSUserToolCurvedPool::GetArea(TileCoord *from, TileCoord *to) const
{
    TileCoord centre;
    worldmath::RoundPositionToTileB(&centre.x, &mCentre.x);
    *from = {centre.x - 1, centre.y - 1, centre.level};
    *to = {centre.x + 1, centre.y + 1, centre.level};
}

float cTSUserToolCurvedPool::Elevation() const
{
    const nTSWorld::LayerVertex centre = VertexAt(mCentre);
    return deckfoundation::DeckElevation(&centre, DeckKind::Pool);
}

// 0x6a8a29
void cTSUserToolCurvedPool::Build()
{
    const float elevation = Elevation();
    TileCoord from, to;
    GetArea(&from, &to);
    SnapState report;
    wallplacement::WallList outline;
    const bool isBuilt = MayStandAt(from, to, elevation, &outline, &report) &&
                         deckfoundation::BuildDeck(mProduct, &from, &to, elevation, mDeckRecord.Get());
    SetPrice();
    if (!isBuilt) {
        mDeckRecord->Shutdown();
        UserToolBuyBuildHelpers::ShowSnapErrors(this, &report, 1);
        return;
    }

    cRZAutoRefCount<cTSUserToolUndoableCurvedPool> pool;
    undorecords::Renew(pool, mUndoManager);
    const nTSWorld::WorldCell centre{from.x + 1, from.y + 1, kPoolLevel};
    int32_t id = 0;
    if (pool->AddPool(&centre, mDirection, &id)) {
        UserToolBuyBuildHelpers::AddPreChild(pool.Get(), mDeckRecord.Get());
        PushUndoable(pool.Get());
    } else {
        pool->Shutdown();
        mDeckRecord->Shutdown();
    }
}

// 0x6a93f1
void cTSUserToolCurvedPool::Remove(const GroundCursorPos *pos)
{
    const float elevation = Elevation();
    auto *const pools = static_cast<nTSWorld::cIWorldCurvedPool *>(worldsvc::GetWorldDB()->GetCurvedPools());
    int32_t id = -1;
    if (!pools->FindPoolAt(pos->x, pos->y, &id)) {
        mDeckRecord->Shutdown();
        return;
    }
    const nTSWorld::CurvedPoolRecord *const pool = pools->GetPool(id);
    if (!pool) return;

    const TileCoord from{pool->mTile[0] - 1, pool->mTile[1] - 1, 0};
    const TileCoord to{pool->mTile[0] + 1, pool->mTile[1] + 1, 0};
    SnapState report; // nobody sees it
    Faults faults(nullptr);
    // ORIGINAL-BUG: 0x6a94e3 goes one row and one column too far: `to` is not in the area.
    deckfoundation::ForEachTile(deckfoundation::OnLevel(from, kPoolLevel), deckfoundation::OnLevel(to, kPoolLevel),
                                [&](const TileCoord &tile) {
                                    const WorldTile place{tile.x, tile.y, tile.level, 0xf};
                                    if (!worldstructure::IsDeckTileClear(&place, true, &report)) faults.Add();
                                });
    if (!faults.None() ||
        !deckfoundation::RemoveDeck(mProduct, &from, &to, elevation, mDeckRecord.Get(), &report)) {
        mDeckRecord->Shutdown();
        return;
    }
    SetPrice();

    cRZAutoRefCount<cTSUserToolUndoableCurvedPool> record;
    undorecords::Renew(record, mUndoManager);
    if (record->RemovePool(id)) {
        UserToolBuyBuildHelpers::AddPostChild(record.Get(), mDeckRecord.Get());
        PushUndoable(record.Get());
    } else {
        record->Shutdown();
        mDeckRecord->Shutdown();
    }
}
