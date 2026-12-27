// The tool that digs ponds (src/ts/cTSUserToolWater.h). Built for size, as the original is.
#include "ts/cTSUserToolWater.h"

#include "gz/cGZTimerService.h"
#include "gz/cIGZMessage2Standard.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "sg/SgSystemService.h"
#include "sg/cFloorManager.h"
#include "sg/cITSSGSystem.h"
#include "sg/cTerrain.h"
#include "ts/TerrainToolFeedback.h"
#include "ts/TerrainToolMath.h"
#include "ts/UndoRecords.h"
#include "ts/cTSUserToolWallFloorIndicators.h"
#include "ui/PaintToolStatics.h"
#include "world/WorldTileMath.h"

#include <algorithm>

TS2_OWNED_STATIC(uint32_t, 10de64c); // ui_build_water_lp

namespace {

constexpr uint32_t kMsgBrushSize = 0x4c86bd75; // data 1: the size, 0 to 2
constexpr uint32_t kStampInterval = 100;
constexpr uint32_t kBrushImage = 0x8b731811;
constexpr uint32_t kBrushImageFlags = 2;
constexpr float kDepthPerSample = 1e-5f; // so small that every corner under the brush goes down by one level

constexpr float kCursorScales[cTSUserToolWater::kBrushSizes] = {2.0f, 5.5f, 10.0f};

uint32_t DigSound() { return ts2_rva_10de64c; }
bool &StaticsLoaded() { return ts2_rva_10dceb0; }
cIGZBuffer *&BrushMask() { return ts2_rva_10dcebc; }

} // namespace

// 0x690f31
cTSUserToolWater::cTSUserToolWater()
    : mInitialized(false), mDigging(false), mNextTime(0), mCanDig(true), mShowsError(false), mLastPos{-1.0f, -1.0f, 0}
{
    mMessageIds.insert(kMsgBrushSize);
}

// 0x690ff8
cTSUserToolWater::~cTSUserToolWater() noexcept { cTSUserToolWater::Shutdown(); }

// 0x691286
cIGZUnknown *__cdecl cTSUserToolWater::Create()
{
    return static_cast<cTSUserToolGroundCursor *>(new cTSUserToolWater);
}

// 0x6917fe
bool __cdecl cTSUserToolWater::LoadStatics()
{
    if (StaticsLoaded()) return true;
    LoadBrushImage(kBrushImage, &BrushMask(), kBrushImageFlags);
    StaticsLoaded() = true;
    return true;
}

// 0x691204
bool cTSUserToolWater::UnidentifiedSlot3(uint32_t message)
{
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    auto *const sent = reinterpret_cast<cIGZUnknown *>(message);
    if (sent->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid()) && standard->GetType() == kMsgBrushSize) {
        SetBrushSize(standard->GetData1());
        return true;
    }
    return cTSUserToolGroundCursor::UnidentifiedSlot3(message);
}

// 0x69132c
bool cTSUserToolWater::Init(uint32_t argument)
{
    if (mInitialized) return true;
    if (!StaticsLoaded()) LoadStatics();
    mWorld = static_cast<nTSWorld::cIWorldDB *>(GetWorldDB());
    mTerrain = mWorld->GetTerrain();
    mInnerCorners.x0 = mWorld->GetMinX() + 1;
    mInnerCorners.y0 = mWorld->GetMinY() + 1;
    mInnerCorners.x1 = mWorld->GetMaxX();
    mInnerCorners.y1 = mWorld->GetMaxY();
    cTSUserToolGroundCursor::Init(argument);
    InitBrush(1, mInnerCorners.x0, mInnerCorners.y0, mInnerCorners.x1, mInnerCorners.y1);
    auto *const scene = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService());
    mSceneTerrain = static_cast<nTSSG::cITerrain *>(scene->GetTerrain());
    mFloorManager = static_cast<nTSSG::cIFloorManager *>(scene->GetFloorManager());
    cRZAutoRefCount<cIGZTimerService> timer;
    QueryServiceInto<cGZTimerService::kServiceId, cIGZTimerService::kIid>(timer.AsPPVoid());
    mTimer = timer.Get();
    mLevelHeight = mWorld->GetLevelHeight();
    SetBrushSize(0);
    mDigging = false;
    mShowsError = false;
    UpdateCursorEffect();
    mMessageIds.AddNotifications(MessageTarget(), nullptr);
    mInitialized = true;
    return true;
}

// 0x69175d
bool cTSUserToolWater::Shutdown()
{
    if (!mInitialized) return true;
    mFloorManager = nullptr;
    mSceneTerrain = nullptr;
    mTerrain = nullptr;
    mWorld = nullptr;
    if (mRecord) {
        if (mRecord->HasChanges()) PushUndoable(mRecord.Get());
        mRecord->Shutdown();
        mRecord = nullptr;
    }
    ShutdownBrush();
    cTSUserToolGroundCursor::Shutdown();
    mMessageIds.RemoveNotifications(MessageTarget(), nullptr);
    mInitialized = false;
    return true;
}

// 0x691699
void cTSUserToolWater::UnidentifiedSlot13()
{
    if (mDigging) Dig(&mLastPos);
}

// 0x6912c6
uint32_t cTSUserToolWater::UnidentifiedSlot15() { return kClassId; }

// 0x68f14f
void cTSUserToolWater::OnDeactivateTool()
{
    cTSUserToolGroundCursor::OnDeactivateTool();
    toolindicators::HideCost(this);
}

// 0x691627
void cTSUserToolWater::UnidentifiedSlot55(GroundCursorPos *pos) { MoveCursorEffect(pos); }

// 0x6914d4
void cTSUserToolWater::UnidentifiedSlot56(GroundCursorPos *pos)
{
    if (pos->level != 0) {
        mErrors.Reset();
        terraintools::ReportNotOnTerrain(this, &mErrors, pos);
        return;
    }
    mShowsError = false;
    if (!mDigging) {
        mDigging = true;
        undorecords::Renew(mRecord, mUndoManager);
        UpdateCursorEffect();
        MoveCursorEffect(pos);
        const Point point{pos->x, pos->y};
        SetPosition(&point);
        Dig(pos);
        mLastPos = *pos;
    }
    terraintools::StartSound(DigSound());
}

// 0x69162f
void cTSUserToolWater::UnidentifiedSlot57(void *)
{
    toolindicators::HideCost(this);
    if (mRecord) {
        if (mRecord->HasChanges()) {
            PushUndoable(mRecord.Get());
        } else {
            mRecord->Shutdown();
        }
    }
    mRecord = nullptr;
    mDigging = false;
    UpdateCursorEffect();
    terraintools::StopSound();
}

// 0x6915d0
void cTSUserToolWater::UnidentifiedSlot58(GroundCursorPos *pos)
{
    mLastPos = *pos;
    if (mTimer->GetTime() >= mNextTime) Dig(pos);
    if (mRecord) toolindicators::ShowCost(this, mRecord->GetTotalCost());
    MoveCursorEffect(pos);
}

// 0x69148b
void cTSUserToolWater::SetPosition(const Point *point)
{
    cTSUserToolTerrainBrush::SetPosition(point);
    SetBrushSize(mBrushSize);
    mBrush.mAction = &cTSUserToolTerrainBrush::DigVertex;
    mBrush.mMask = BrushMask();
    mBrush.mAngle = 0.0f;
    mBrush.mThreshold = 0;
    mBrush.mStrength = kDepthPerSample;
}

// 0x68f3c9
bool cTSUserToolWater::IsInnerCorner(int32_t x, int32_t y) const
{
    return x >= mInnerCorners.x0 && x <= mInnerCorners.x1 && y >= mInnerCorners.y0 && y <= mInnerCorners.y1;
}

// 0x6918dc
bool cTSUserToolWater::DigVertex(int32_t x, int32_t y, Brush *brush)
{
    if (!mCanDig || brush->mSample <= brush->mThreshold || !IsInnerCorner(x, y)) return false;
    const float height = mWorld->GetGroundElevation(x, y);
    const float depth = static_cast<float>(brush->mSample - brush->mThreshold) * brush->mStrength;
    const float dug = RoundDownToLevel(height - depth);
    return dug != height && mRecord->SetHeight(x, y, dug, &mCanDig, &mErrors);
}

// 0x6910fe
void cTSUserToolWater::Dig(const GroundCursorPos *pos)
{
    if (!mDigging) return;
    mCanDig = true;
    RemoveAllTooltips();
    mErrors.Reset();
    if (pos->level != 0) {
        ShowError(true);
        terraintools::ReportNotOnTerrain(this, &mErrors, pos);
        return;
    }
    const Point point{pos->x, pos->y};
    ApplyAt(&point);
    mNextTime = mTimer->GetTime() + kStampInterval;
    if (HasTouched()) {
        mRecord->UpdateWater();
        ShowError(false);
    } else {
        ShowError(true);
        if (!mErrors.Reports().empty()) UserToolBuyBuildHelpers::ShowSnapErrors(this, &mErrors, 1);
    }
    if (!mCanDig) ShowErrorTooltip(false);
}

// 0x6912cc
float cTSUserToolWater::RoundDownToLevel(float height) const
{
    return static_cast<float>(terraintools::RoundDown(height / mLevelHeight)) * mLevelHeight;
}

// 0x6916af
void cTSUserToolWater::MoveCursorEffect(const GroundCursorPos *pos)
{
    GroundCursorPos corner;
    worldmath::RoundPositionDown(&corner.x, &pos->x);
    PlaceCursorEffect(&corner);
}

// 0x6916d7
void cTSUserToolWater::SetBrushSize(uint32_t size)
{
    mBrushSize = std::min(size, kBrushSizes - 1);
    mBrush.mSize = static_cast<float>(mBrushSize) * 4.5f + 1.0f;
    SetCursorEffectScale(kCursorScales[mBrushSize]);
}

// 0x691743
void cTSUserToolWater::ShowError(bool show)
{
    if (show == mShowsError) return;
    mShowsError = show;
    UpdateCursorEffect();
}

// 0x691844 (the names are at 0x10276e0-0x10276e8, never written)
void cTSUserToolWater::UpdateCursorEffect()
{
    ReplaceCursorEffect(!mDigging ? "waterPondInactive" : mShowsError ? "waterPondError" : "waterPondActive");
    SetCursorEffectScale(kCursorScales[mBrushSize]);
}
