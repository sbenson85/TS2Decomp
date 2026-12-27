// The tool that lays floor patterns (src/ts/cTSUserToolFloorPattern.h). Built for size, as the original is.
#include "ts/cTSUserToolFloorPattern.h"

#include "gz/cHitTrackPlayerServices.h" // GetCachedSoundSystem
#include "gz/cIGZMessage2Standard.h"
#include "rz/StaticGetters2.h"
#include "rz/cIGZVariant.h"
#include "sg/SgSystemService.h"
#include "sg/cFloorManager.h"
#include "sg/cITSSGSystem.h"
#include "ts/UndoRecords.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cTSUserToolFloorPatternLaying.h"
#include "ts/cTSUserToolUndoableFloorElevation.h"
#include "ts/cTSUserToolWallFloorIndicators.h"
#include "ui/cTSMainToolbar.h"
#include "world/WorldTileMath.h"

#include <algorithm>

using nTSWorld::WorldCell;
using nTSWorld::WorldName;
using nTSWorld::WorldTile;
using worldmath::TileQuadrant;

namespace {

constexpr uint32_t kMessageTurn = 0xacb3a629;               // data 1 above 0: one way, else the other
constexpr uint32_t kMessageToggleQuarterTiles = 0xb1265ef3;

constexpr int8_t kNoSegments = -1; // a tile that is not one
constexpr int8_t kWholeTile = 0xf;
constexpr float kQuarter = 0.25f; // of a tile
constexpr uint32_t kPlaySoundEvent = 1;

// The rotations of a pattern, as the toolbar keeps them: one bit each.
constexpr uint16_t kFirstRotation = 1;
constexpr uint16_t kLastRotation = 8;

// What cTSUserToolBase::PickFloorOrCeiling found.
constexpr uint32_t kPickedFloor = 1;
constexpr uint32_t kPickedCeiling = 2;

cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

void UpdateFloors()
{
    auto *const scene = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService());
    static_cast<nTSSG::cIFloorManager *>(scene->GetFloorManager())->Update();
}

void TurnPattern(bool forward)
{
    cITSMainToolbar *const toolbar = Toolbar();
    uint16_t rotation = toolbar->UnidentifiedB4();
    if (forward) rotation = rotation == kLastRotation ? kFirstRotation : static_cast<uint16_t>(rotation * 2);
    else rotation = rotation == kFirstRotation ? kLastRotation : static_cast<uint16_t>(rotation / 2);
    toolbar->SetUnidentifiedB4(rotation);
}

bool IsSameTile(const WorldTile &a, const WorldTile &b)
{
    return a.x == b.x && a.y == b.y && a.level == b.level && a.segments == b.segments;
}

WorldCell CellOf(const WorldTile &tile) { return {tile.x, tile.y, tile.level}; }

} // namespace

// 0x684d32
cTSUserToolFloorPattern::cTSUserToolFloorPattern()
    : mPattern{},
      mStart{0, 0, 0, kNoSegments},
      mCurrent{0, 0, 0, kNoSegments},
      mMode(kLayRectangle),
      mChosenMode(kLayRectangle),
      mPushing(false),
      mCanLay(false),
      mTooExpensive(false),
      mOnCeiling(false),
      mCeilingLevel(1)
{
}

// 0x684dc5
cTSUserToolFloorPattern::~cTSUserToolFloorPattern() noexcept = default;

// 0x684f0a
cIGZUnknown *__cdecl cTSUserToolFloorPattern::Create() { return new cTSUserToolFloorPattern; }

void cTSUserToolFloorPattern::RenewRecord()
{
    undorecords::Renew(mRecord, mUndoManager);
    mRecord->mIsPreview = true;
}

// 0x684f45
bool cTSUserToolFloorPattern::Init(uint32_t a1)
{
    cTSUserToolGroundBased::Init(a1);
    void *name = nullptr; // DEVIATION(init): 0x684f45 leaves it unset for a variant without a pointer
    reinterpret_cast<cIGZVariant *>(a1)->GetValVoidPtr(&name);
    mPattern.text = static_cast<const char *>(name);
    UserToolBuyBuildHelpers::EnableToolShortcuts(this, true);
    if (!mRecord) RenewRecord();
    mChosenMode = kLayRectangle;
    mMode = kLayRectangle;
    return true;
}

// 0x685938 (folded)
bool cTSUserToolFloorPattern::Shutdown()
{
    if (mRecord) {
        mRecord->Shutdown();
        mRecord = nullptr;
    }
    return true;
}

// 0x684f3f
uint32_t cTSUserToolFloorPattern::UnidentifiedSlot15() { return kClassId; }

void cTSUserToolFloorPattern::RefreshPreview()
{
    if (mRecord) mRecord->Commit();
    UpdateFloors();
    const TileQuadrant quadrant{mCurrent.x, mCurrent.y, mCurrent.level, static_cast<uint8_t>(mCurrent.segments)};
    float centre[3];
    worldmath::QuadrantCentre(centre, &quadrant);
    mCurrent = {-1, -1, 0, kNoSegments};
    // QuadrantCentre copies the integer level bits into centre[2]; construct GroundCursorPos directly without type punning.
    GroundCursorPos at{centre[0], centre[1], quadrant.level};
    UnidentifiedSlot55(&at);
}

// 0x684fbe
uint32_t cTSUserToolFloorPattern::UnidentifiedSlot10(uint32_t a1, uint32_t a2)
{
    if (static_cast<uint8_t>(a2)) return true;
    if (!a1) return false;
    auto *const message = reinterpret_cast<cIGZMessage2Standard *>(a1);
    switch (message->GetType()) {
    case kMessageTurn:
        TurnPattern(static_cast<int32_t>(message->GetData1()) > 0);
        break;
    case kMessageToggleQuarterTiles:
        Toolbar()->SetUnidentifiedAC(!Toolbar()->UnidentifiedAC());
        break;
    default:
        return cTSUserToolGroundBased::UnidentifiedSlot10(a1, false);
    }
    RefreshPreview();
    return true;
}

// 0x685954
void cTSUserToolFloorPattern::UnidentifiedSlot11(uint32_t command)
{
    switch (static_cast<uint16_t>(command)) {
    case kCommandLayRectangle: mChosenMode = kLayRectangle; break;
    case kCommandTakeRectangle: mChosenMode = kTakeRectangle; break;
    case kCommandFillRoom: mChosenMode = kFillRoom; break;
    case kCommandClearRoom: mChosenMode = kClearRoom; break;
    }
    if (!mButtonDown) mMode = mChosenMode;
    Preview();
}

// 0x685eaa
void cTSUserToolFloorPattern::UnidentifiedSlot12()
{
    if (mRecord && !mPushing) floorlaying::ReapplyChanges(mRecord.Get());
}

// 0x68546e
void cTSUserToolFloorPattern::OnButtonEvent(uint32_t, const int32_t *pos)
{
    GroundCursorPos position{-1.0f, -1.0f, 0};
    bool onFloor;
    mOnCeiling = false;
    if (mButtonDown && mLockFloorLevel && mHasValidPos) {
        onFloor = PickFloorAtLevel(pos[0], pos[1], mCursorPos.level, &position.x);
    } else {
        const uint32_t picked = PickFloorOrCeiling(pos[0], pos[1], &position.x);
        onFloor = picked == kPickedFloor;
        mOnCeiling = picked == kPickedCeiling;
    }
    if (mOnCeiling) mCeilingLevel = position.level;

    if (!onFloor && mCursorOnLot) UnidentifiedSlot60();
    const nTSWorld::WorldPoint point{position.x, position.y, position.level};
    if (mWorldDB->IsInWorldPoint(&point)) {
        if (!mCursorOnLot) UnidentifiedSlot59();
        SetCursorPos(&position);
    } else if (mCursorOnLot) {
        UnidentifiedSlot60();
    }
}

// 0x684e4c
void cTSUserToolFloorPattern::OnDeactivateTool()
{
    cTSUserToolGroundBased::OnDeactivateTool();
    if (mRecord) mRecord->Commit();
    toolindicators::HideCost(this);
    toolindicators::HideDimensions(this);
    RemoveAllTooltips();
    mFaults.Reset();
}

// 0x684e2e
void cTSUserToolFloorPattern::UnidentifiedSlot50()
{
    if (mRecord) mRecord->Commit();
    toolindicators::HideCost(this);
    toolindicators::HideDimensions(this);
}

WorldTile cTSUserToolFloorPattern::TileAt(const GroundCursorPos *position)
{
    WorldTile tile;
    return *floorlaying::TileUnder(&tile, position, mWorldDB, mOnCeiling);
}

// 0x685644
void cTSUserToolFloorPattern::UnidentifiedSlot55(GroundCursorPos *pos)
{
    const WorldTile tile = TileAt(pos);
    if (IsSameTile(tile, mCurrent)) return;
    mCurrent = tile;
    mStart = tile;
    Preview();
}

// 0x685551
void cTSUserToolFloorPattern::UnidentifiedSlot56(GroundCursorPos *pos)
{
    RemoveAllTooltips();
    // ORIGINAL-BUG: a record made here lays its floors at once instead of previewing them (0x685551); Init and letting go
    // of the button leave none to make.
    if (!mRecord) undorecords::Renew(mRecord, mUndoManager);
    mCurrent = TileAt(pos);
    mStart = mCurrent;
}

// 0x6856b0
void cTSUserToolFloorPattern::UnidentifiedSlot57(void *pos)
{
    if (!mRecord) return;
    if (!mUnidentified4C) {
        if (mCanLay) {
            if (mMode == kLayRectangle || mMode == kFillRoom) LevelGround();
            if (cIGZSndSys *const sound = GetCachedSoundSystem())
                sound->PostEvent(kPlaySoundEvent, ts2_rva_10de600, 0, 0, 0);
            mPushing = true;
            PushUndoable(mRecord.Get());
            mPushing = false;
            RenewRecord();
        } else {
            if (!mFaults.Reports().empty()) UserToolBuyBuildHelpers::ShowSnapErrors(this, &mFaults, true);
            if (mTooExpensive) {
                ShowErrorTooltip(false);
                mTooExpensive = false;
            }
            mRecord->Commit();
        }
    }
    mCurrent = TileAt(static_cast<const GroundCursorPos *>(pos));
    mMode = mChosenMode;
    mStart = mCurrent;
}

// The ground under the new floor becomes as high as where the button went down, by a record that is done before the floor's.
void cTSUserToolFloorPattern::LevelGround()
{
    cRZAutoRefCount<cTSUserToolUndoableFloorElevation> ground;
    undorecords::Renew(ground, mUndoManager);
    const WorldCell start = CellOf(mStart);
    const WorldTile startCorner{start.x, start.y, start.level};
    const float elevation = mWorldDB->GetElevation(&startCorner);
    if (mMode == kLayRectangle) {
        const WorldCell current = CellOf(mCurrent);
        const int32_t margin = start.level != 0 ? 1 : 0;
        WorldCell from;
        WorldCell to;
        floorlaying::CornersAround(&start, &current, margin, &from, &to);
        floorlaying::LevelCorners(ground.Get(), &from, &to, elevation);
    } else {
        floorlaying::LevelRoom(ground.Get(), &start, elevation);
    }
    UserToolBuyBuildHelpers::AddPreChild(mRecord.Get(), ground.Get());
}

// 0x6855c6
void cTSUserToolFloorPattern::UnidentifiedSlot58(GroundCursorPos *pos)
{
    if (mUnidentified4C) return;
    const WorldTile tile = TileAt(pos);
    if (IsSameTile(tile, mCurrent)) return;
    mCurrent = tile;
    Toolbar()->SetUnidentifiedAC(false); // a rectangle is of whole tiles
    Preview();
}

// 0x685baf
void cTSUserToolFloorPattern::Preview()
{
    toolindicators::HideCost(this);
    toolindicators::HideDimensions(this);
    if (mCurrent.segments == kNoSegments || mStart.segments == kNoSegments) return;

    mRecord->Commit();
    mFaults.Reset();
    const bool takes = mMode == kTakeRectangle || mMode == kClearRoom;
    const WorldName pattern = takes ? mWorldDB->GetEmptyPatternName() : mPattern;
    mCanLay = false;
    if (mMode == kFillRoom || mMode == kClearRoom) {
        mCanLay = floorlaying::FillRoom(&pattern, &mCurrent, false, mRecord.Get(), &mFaults, this, !mOnCeiling);
        toolindicators::ShowLength(this, static_cast<float>(floorlaying::CountQuarters(mRecord.Get())) * kQuarter);
    } else {
        LayRectangle(&pattern);
        const int32_t x = mCurrent.x + (mCurrent.x > mStart.x ? 1 : -1);
        const int32_t y = mCurrent.y + (mCurrent.y > mStart.y ? 1 : -1);
        toolindicators::ShowRectangle(this, x, y, mStart.x, mStart.y, false);
    }

    const int32_t cost = mRecord->GetTotalCost();
    toolindicators::ShowCost(this, cost);
    mTooExpensive = !UserToolBuyBuildHelpers::CanAfford(cost);
    if (mTooExpensive) mCanLay = false;
}

// Lays the pattern where it may lie; one tile that takes it is enough. What is only a part of a tile when the button goes
// down is whole tiles once the mouse has moved to another.
void cTSUserToolFloorPattern::LayRectangle(const WorldName *pattern)
{
    const auto layOn = [this, pattern](const WorldTile &tile) {
        return mOnCeiling ? floorlaying::TryLayCeiling(pattern, &tile, mRecord.Get(), nullptr, this)
                          : floorlaying::TryLayFloor(pattern, &tile, mRecord.Get(), nullptr, this);
    };
    if (IsSameTile(mCurrent, mStart)) {
        mCanLay = layOn(mCurrent);
        return;
    }
    const int32_t maxX = std::max(mStart.x, mCurrent.x);
    const int32_t maxY = std::max(mStart.y, mCurrent.y);
    for (int32_t x = std::min(mStart.x, mCurrent.x); x <= maxX; ++x) {
        for (int32_t y = std::min(mStart.y, mCurrent.y); y <= maxY; ++y) {
            if (layOn({x, y, mStart.level, kWholeTile})) mCanLay = true;
        }
    }
}
