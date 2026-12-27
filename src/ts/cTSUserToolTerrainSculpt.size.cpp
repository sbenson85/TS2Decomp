// The tool that raises, lowers and smooths the terrain (src/ts/cTSUserToolTerrainSculpt.h). Built for size, as the original
// is.
#include "ts/cTSUserToolTerrainSculpt.h"

#include "compgeom/CompGeom.h"
#include "gz/cGZAny.h"
#include "gz/cGZTimerService.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPropertySet.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cIGZVariant.h"
#include "rz/cRZString.h"
#include "sg/SgSystemService.h"
#include "sg/cFloorManager.h"
#include "sg/cITSSGSystem.h"
#include "sg/cTerrain.h"
#include "ts/TerrainToolFeedback.h"
#include "ts/TerrainToolMath.h"
#include "ts/UndoRecords.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSUserToolWallFloorIndicators.h"
#include "ui/cTSUIServiceManager.h" // AcquireSettingsService

#include <algorithm>
#include <utility>

namespace {

constexpr uint32_t kMsgBrushSize = 0x4c86bd75; // data 1: the size, 0 to 2
constexpr uint32_t kStampInterval = 100;
constexpr uint32_t kFloorsChanged = 3; // what the world-changed message says
constexpr uint32_t kBrushImageFlags = 2;

// The brushes in the catalogue, by mode; the tool window names the mode the same way.
constexpr const char *kModeNames[] = {"", "raise", "lower", "smooth"};

constexpr float kCursorScales[cTSUserToolTerrainSculpt::kBrushSizes] = {2.0f, 5.5f, 10.0f};

// How far a smoothed corner goes towards the average of those round it.
void ReadSmoothFactor(float *out)
{
    gz::AnyFloat32 factor(0.2f);
    ScopedRef service;
    AcquireSettingsService(&service);
    if (auto *const settings = static_cast<cIGZPropertySetString *>(service.mObject)) {
        const GZServiceString key("smoothFactor");
        settings->GetPropertyValue(&key, &factor);
    }
    service.ReleaseObject();
    *out = factor.mValue;
}

} // namespace

// 0x68ee18
cTSUserToolTerrainSculpt::cTSUserToolTerrainSculpt()
    : mInitialized(false), mSculpting(false), mNextTime(0), mBrushSize(0), mCanSculpt(true), mShowsError(false),
      mInverted(0), mBaseMode(kRaise), mMode(kNoMode), mLastPos{-1.0f, -1.0f, 0}
{
    mMessageIds.insert(kMsgBrushSize);
}

// 0x68ef01
cTSUserToolTerrainSculpt::~cTSUserToolTerrainSculpt() noexcept { cTSUserToolTerrainSculpt::Shutdown(); }

// 0x68f1e1
cIGZUnknown *__cdecl cTSUserToolTerrainSculpt::Create()
{
    return static_cast<cTSUserToolGroundCursor *>(new cTSUserToolTerrainSculpt);
}

// 0x68f15f
bool cTSUserToolTerrainSculpt::UnidentifiedSlot3(uint32_t message)
{
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    auto *const sent = reinterpret_cast<cIGZUnknown *>(message);
    if (sent->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid()) && standard->GetType() == kMsgBrushSize) {
        SetBrushSize(standard->GetData1());
        return true;
    }
    return cTSUserToolGroundCursor::UnidentifiedSlot3(message);
}

// 0x68f227
bool cTSUserToolTerrainSculpt::Init(uint32_t argument)
{
    if (mInitialized) return true;
    mWorld = static_cast<nTSWorld::cIWorldDB *>(GetWorldDB());
    mInnerCorners.x0 = mWorld->GetMinX() + 1;
    mInnerCorners.y0 = mWorld->GetMinY() + 1;
    mInnerCorners.x1 = mWorld->GetMaxX();
    mInnerCorners.y1 = mWorld->GetMaxY();
    mTerrain = mWorld->GetTerrain();
    cTSUserToolGroundCursor::Init(argument);
    InitBrush(1, mInnerCorners.x0, mInnerCorners.y0, mInnerCorners.x1, mInnerCorners.y1);
    auto *const scene = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService());
    mSceneTerrain = static_cast<nTSSG::cITerrain *>(scene->GetTerrain());
    mFloorManager = static_cast<nTSSG::cIFloorManager *>(scene->GetFloorManager());

    void *mode;
    reinterpret_cast<cIGZVariant *>(argument)->GetValVoidPtr(&mode);
    FindMode(static_cast<const char *>(mode));
    // A tool that was shut down keeps its mode, so the brush of the same mode is not loaded again (0x68f8d0).
    SetMode(mBaseMode);
    mSculpting = false;
    mShowsError = false;
    UpdateCursorEffect();
    SetBrushSize(0);

    cRZAutoRefCount<cIGZTimerService> timer;
    QueryServiceInto<cGZTimerService::kServiceId, cIGZTimerService::kIid>(timer.AsPPVoid());
    mTimer = timer.Get();
    mLevelHeight = mWorld->GetLevelHeight();
    mMessageIds.AddNotifications(MessageTarget(), nullptr);
    mInitialized = true;
    return true;
}

// 0x68fa7e
bool cTSUserToolTerrainSculpt::Shutdown()
{
    if (!mInitialized) return true;
    mSceneTerrain = nullptr;
    mTerrain = nullptr;
    mWorld = nullptr;
    if (mRecord) {
        if (!mRecord->mVertices.empty()) PushUndoable(mRecord.Get());
        mRecord->Shutdown();
        mRecord = nullptr;
    }
    ShutdownBrush();
    cTSUserToolGroundCursor::Shutdown();
    mMessageIds.RemoveNotifications(MessageTarget(), nullptr);
    mInitialized = false;
    return true;
}

// 0x68fd17
void cTSUserToolTerrainSculpt::UnidentifiedSlot11(uint32_t command)
{
    switch (static_cast<uint16_t>(command)) {
    case kCommandNormal: SetInverted(0); break;
    case kCommandInvert: SetInverted(1); break;
    }
}

// 0x68f6ce
void cTSUserToolTerrainSculpt::UnidentifiedSlot13()
{
    if (mSculpting) Sculpt(&mLastPos);
}

// 0x68f221
uint32_t cTSUserToolTerrainSculpt::UnidentifiedSlot15() { return kClassId; }

// 0x68f14f
void cTSUserToolTerrainSculpt::OnDeactivateTool()
{
    cTSUserToolGroundCursor::OnDeactivateTool();
    toolindicators::HideCost(this);
}

// 0x68f6e4
void cTSUserToolTerrainSculpt::UnidentifiedSlot55(GroundCursorPos *pos)
{
    const GroundCursorPos corner{static_cast<float>(terraintools::RoundToNearest(pos->x)),
                                 static_cast<float>(terraintools::RoundToNearest(pos->y)), pos->level};
    PlaceCursorEffect(&corner);
}

// 0x68f4cf
void cTSUserToolTerrainSculpt::UnidentifiedSlot56(GroundCursorPos *pos)
{
    if (pos->level != 0) {
        mErrors.Reset();
        terraintools::ReportNotOnTerrain(this, &mErrors, pos);
        return;
    }
    mShowsError = false;
    if (!mSculpting) {
        mSculpting = true;
        mNextTime = 0;
        undorecords::Renew(mRecord, mUndoManager);
        mRecord->SetCostPerUnit(static_cast<float>(static_cast<int32_t>(mProduct->GetPrice())));
        const Point point{pos->x, pos->y};
        SetPosition(&point);
        Sculpt(pos);
        mLastPos = *pos;
    }
    UpdateCursorEffect();
    UnidentifiedSlot55(pos);
    terraintools::StartSound(terraintools::SculptSound());
}

// 0x68f65b
void cTSUserToolTerrainSculpt::UnidentifiedSlot57(void *)
{
    toolindicators::HideCost(this);
    if (mRecord) {
        if (!mRecord->mVertices.empty()) {
            PushUndoable(mRecord.Get());
            mRecord->PostWorldChangedMessage(kFloorsChanged);
        } else {
            mRecord->Shutdown();
        }
        mRecord = nullptr;
    }
    mSculpting = false;
    mShowsError = false;
    UpdateCursorEffect();
    terraintools::StopSound();
}

// 0x68f604
void cTSUserToolTerrainSculpt::UnidentifiedSlot58(GroundCursorPos *pos)
{
    if (!mSculpting) return;
    UnidentifiedSlot55(pos);
    mLastPos = *pos;
    Sculpt(pos);
    if (mRecord) toolindicators::ShowCost(this, mRecord->GetTotalCost());
}

// 0x68f3a4
void cTSUserToolTerrainSculpt::SetPosition(const Point *point)
{
    cTSUserToolTerrainBrush::SetPosition(point);
    SetBrushSize(mBrushSize);
    mBrush.mAngle = 0.0f;
    mBrush.mThreshold = 0;
}

// 0x68f3c9
bool cTSUserToolTerrainSculpt::IsInnerCorner(int32_t x, int32_t y) const
{
    return x >= mInnerCorners.x0 && x <= mInnerCorners.x1 && y >= mInnerCorners.y0 && y <= mInnerCorners.y1;
}

// 0x68f74e
bool cTSUserToolTerrainSculpt::RaiseVertex(int32_t x, int32_t y, Brush *brush)
{
    if (!mCanSculpt || brush->mSample == 0) return false;
    const float height = mWorld->GetGroundElevation(x, y);
    const int32_t steps =
        terraintools::RoundUp((static_cast<float>(brush->mSample) * brush->mStrength + height) / mLevelHeight);
    const float raised = static_cast<float>(steps) * mLevelHeight;
    return raised != height && mRecord->SetHeight(x, y, raised, &mCanSculpt, &mErrors);
}

// 0x68f3fa
bool cTSUserToolTerrainSculpt::LowerVertex(int32_t x, int32_t y, Brush *brush)
{
    if (!mCanSculpt || brush->mSample == 0) return false;
    const float height = mWorld->GetGroundElevation(x, y);
    const int32_t steps =
        terraintools::RoundDown((height - static_cast<float>(brush->mSample) * brush->mStrength) / mLevelHeight);
    const float lowered = static_cast<float>(steps) * mLevelHeight;
    return lowered != height && mRecord->SetHeight(x, y, lowered, &mCanSculpt, &mErrors);
}

// 0x68fb0a
bool cTSUserToolTerrainSculpt::SmoothVertex(int32_t x, int32_t y, Brush *brush)
{
    if (!mCanSculpt) return false;
    if (!IsInnerCorner(x, y)) return true;
    const int32_t reach = brush->mSize <= 2.0f ? 1 : 3;
    const int32_t side = 2 * reach + 1;
    float sum = 0.0f;
    for (int32_t down = -reach; down <= reach; ++down) {
        for (int32_t across = -reach; across <= reach; ++across) sum += mWorld->GetGroundElevation(x + across, y + down);
    }
    const float average = sum * (1.0f / static_cast<float>(side * side));
    const float height = mWorld->GetGroundElevation(x, y);
    float factor; // from memory: returned on the x87 stack it would carry the sum below on in double precision
    ReadSmoothFactor(&factor);
    const int32_t steps = terraintools::RoundToNearest(((average - height) * factor + height) / mLevelHeight);
    const float smoothed = static_cast<float>(steps) * mLevelHeight;
    if (!nGZCompGeom::NearlyEqual(smoothed, height)) mRecord->SetHeight(x, y, smoothed, &mCanSculpt, &mErrors);
    return true;
}

// 0x68f01c
void cTSUserToolTerrainSculpt::Sculpt(const GroundCursorPos *pos)
{
    if (!mSculpting) return;
    const uint32_t now = mTimer->GetTime();
    if (now < mNextTime) return;
    mCanSculpt = true;
    RemoveAllTooltips();
    if (!mBrush.mAction || !mBrush.mMask) return;
    mErrors.Reset();
    if (pos->level != 0) {
        ShowError(true);
        terraintools::ReportNotOnTerrain(this, &mErrors, pos);
        return;
    }
    const Point point{pos->x, pos->y};
    ApplyAt(&point);
    mRecord->UpdateWater();
    mNextTime = now + kStampInterval;
    PostTouched();
    if (!mCanSculpt) ShowErrorTooltip(false);
    if (HasTouched()) {
        ShowError(false);
    } else {
        ShowError(true);
        if (!mErrors.Reports().empty()) UserToolBuyBuildHelpers::ShowSnapErrors(this, &mErrors, 1);
    }
}

// 0x68fe30
void cTSUserToolTerrainSculpt::PostTouched()
{
    if (HasTouched() && mRecord) mRecord->PostTerrainChanged(&mBrush.mTouched);
}

// 0x68f853
void cTSUserToolTerrainSculpt::SetBrushSize(uint32_t size)
{
    mBrushSize = std::min(size, kBrushSizes - 1);
    mBrush.mSize = static_cast<float>(mBrushSize) * 4.5f + 1.0f;
    SetCursorEffectScale(kCursorScales[mBrushSize]);
}

// 0x68f8bf
void cTSUserToolTerrainSculpt::SetMode(uint32_t mode)
{
    if (mode == mMode) return;
    mMode = mode;
    mProduct = static_cast<cITSProductTerrainSculptBrush *>(
        TSGlobals()->GetCatalog()->FindTerrainBrush(kModeNames[mode]));
    if (!mProduct) return;
    cRZAutoRefCount<cIGZBuffer> mask;
    LoadBrushImage(mProduct->GetProfileTextureId(), mask.AsOut(), kBrushImageFlags);
    if (!mask) return;
    mBrush.mStrength = mProduct->GetStrength();
    mBrush.mMask = mask;
    mBrush.mAction = ActionForMode();
    UpdateCursorEffect();
}

// 0x68f9a6
void cTSUserToolTerrainSculpt::SetInverted(uint32_t inverted)
{
    if (inverted == mInverted) return;
    mInverted = inverted;
    uint32_t mode = mBaseMode;
    if (inverted == 1) {
        if (mode == kRaise) {
            mode = kLower;
        } else if (mode == kLower) {
            mode = kRaise;
        }
    }
    SetMode(mode);
}

// 0x68f9df
void cTSUserToolTerrainSculpt::FindMode(const char *name)
{
    const cRZString wanted(name);
    mBaseMode = kRaise;
    for (const uint32_t mode : {kRaise, kLower, kSmooth}) {
        if (wanted.IsEqual(kModeNames[mode], false)) {
            mBaseMode = mode;
            break;
        }
    }
}

// 0x68f81f
cTSUserToolTerrainBrush::VertexAction cTSUserToolTerrainSculpt::ActionForMode() const
{
    switch (mMode) {
    case kLower: return &cTSUserToolTerrainBrush::LowerVertex;
    case kSmooth: return &cTSUserToolTerrainBrush::SmoothVertex;
    default: return &cTSUserToolTerrainBrush::RaiseVertex;
    }
}

// 0x68fa64
void cTSUserToolTerrainSculpt::ShowError(bool show)
{
    if (show == mShowsError) return;
    mShowsError = show;
    UpdateCursorEffect();
}

// 0x68fd38 (the names are at 0x1026f58-0x1026f74, never written)
void cTSUserToolTerrainSculpt::UpdateCursorEffect()
{
    const char *effect = "terrainRaiseInactive";
    switch (mMode) {
    case kRaise:
        if (mSculpting) effect = mShowsError ? "terrainRaiseError" : "terrainRaiseActive";
        break;
    case kLower:
        effect = !mSculpting ? "terrainLowerInactive" : mShowsError ? "terrainLowerError" : "terrainLowerActive";
        break;
    case kSmooth:
        effect = mSculpting ? "smoothToolActive" : "smoothToolInactive";
        break;
    }
    ReplaceCursorEffect(effect);
    SetCursorEffectScale(kCursorScales[mBrushSize]);
}
