// The tool that paints the terrain (src/ts/cTSUserToolTerrainPaint.h). Built for size, as the original is.
#include "ts/cTSUserToolTerrainPaint.h"

#include "app/AppInit.h" // GetAppOptionList
#include "gz/cGZTimerService.h"
#include "gz/cIGZMessage2Standard.h"
#include "rz/RZTextParse.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "rz/cIGZVariant.h"
#include "rz/cRZFile.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZString.h"
#include "sg/SgSystemService.h"
#include "sg/cFloorManager.h"
#include "sg/cITSSGSystem.h"
#include "ts/TerrainToolFeedback.h"
#include "ts/TerrainToolMath.h"
#include "ts/UndoRecords.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSUserToolWallFloorIndicators.h"
#include "ui/PaintToolStatics.h"
#include "world/WorldHeights.h"

#include <algorithm>
#include <list>

using nTSCatalogProducts::cITSProductTerrainPaint;
using nTSWorld::WorldPoint;
using nTSWorld::WorldTile;

namespace {

constexpr uint32_t kMsgBrushSize = 0x4c86bd75;      // data 1: the size, 0 to 2
constexpr uint32_t kMsgProductRemoved = 0x0ec2b981; // the object: the product

constexpr uint32_t kBrushImage = 0x0b8af6ba;
constexpr uint32_t kBrushImageFlags = 2;
constexpr uint32_t kParameterFilesOption = 0x0c4f28ba;
constexpr float kDefaultStrength = 1.0f;
constexpr uint32_t kDefaultInterval = 100;

constexpr float kVerticesPerPrice = 1000.0f; // a paint's price buys so many
constexpr uint8_t kReduceOthers = 1;
constexpr int8_t kWholeTile = 0xf;

constexpr float kCursorScales[cTSUserToolTerrainPaint::kBrushSizes] = {1.5f, 6.9f, 13.0f};

float &BrushStrength() { return ts2_rva_1026f78; }
uint32_t &StampInterval() { return ts2_rva_1026f7c; }
bool &StaticsLoaded() { return ts2_rva_10dce78; }
cIGZBuffer *&BrushMask() { return ts2_rva_10dce84; }

void ShowGrid(bool show)
{
    auto *const scene = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService());
    if (auto *const floors = static_cast<nTSSG::cIFloorManager *>(scene->GetFloorManager())) {
        floors->ShowGrid(show, false, 0.0f);
    }
}

} // namespace

// 0x68fe53
cTSUserToolTerrainPaint::cTSUserToolTerrainPaint()
    : mInitialized(false), mPainting(false), mPaintRemoved(false), mCanPaint(true), mRemoving(0), mNextTime(0),
      mBrushSize(0), mLastPos{-1.0f, -1.0f, 0}, mErrorReported(false)
{
    mMessageIds.insert(kMsgBrushSize);
    mMessageIds.insert(kMsgProductRemoved);
}

// 0x68ff5a
cTSUserToolTerrainPaint::~cTSUserToolTerrainPaint() noexcept { cTSUserToolTerrainPaint::Shutdown(); }

// 0x6903b0
cIGZUnknown *__cdecl cTSUserToolTerrainPaint::Create()
{
    return static_cast<cTSUserToolGroundCursor *>(new cTSUserToolTerrainPaint);
}

// 0x690e4e
bool __cdecl cTSUserToolTerrainPaint::LoadStatics()
{
    if (StaticsLoaded()) return true;
    LoadBrushImage(kBrushImage, &BrushMask(), kBrushImageFlags);
    LoadBrushParameters();
    StaticsLoaded() = true;
    return true;
}

// 0x690b2f
void __cdecl cTSUserToolTerrainPaint::LoadBrushParameters()
{
    cRZString value;
    cRZIniFile ini;
    std::list<GZString, GZServiceAllocator<GZString>> paths;
    appinit::GetAppOptionList(kParameterFilesOption, &paths, 1, 0, -1);
    for (auto entry = paths.rbegin(); entry != paths.rend(); ++entry) {
        const cRZString path(entry->c_str());
        if (!cRZFile::PathExists(path)) continue;
        ini.SetPath(path);
        // A file without a value puts back the default, whatever the files before it said.
        const cRZString section("PaintBrushParameters");
        BrushStrength() = ini.GetString(section, cRZString("PaintBrushStrength"), &value)
                              ? static_cast<float>(rztext::ParseDouble(value.ToChar()))
                              : kDefaultStrength;
        StampInterval() = ini.GetString(section, cRZString("PaintBrushApplicationInterval"), &value)
                              ? StringKeyParser::ParseNumber(value.ToChar())
                              : kDefaultInterval;
    }
}

// 0x690228
bool cTSUserToolTerrainPaint::UnidentifiedSlot3(uint32_t message)
{
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    auto *const sent = reinterpret_cast<cIGZUnknown *>(message);
    if (sent->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid())) {
        const uint32_t type = standard->GetType();
        if (type == kMsgBrushSize) {
            SetBrushSize(standard->GetData1());
            return true;
        }
        if (type == kMsgProductRemoved) {
            cIGZUnknown *const product = standard->GetIGZUnknown();
            cRZAutoRefCount<cITSProductTerrainPaint> removed;
            if (mPaint && product && product->QueryInterface(cITSProductTerrainPaint::kIid, removed.AsPPVoid())) {
                mPaintRemoved = mPaint.Get() == removed.Get() ||
                                cRZString(mPaint->GetStringId()).IsEqual(cRZString(removed->GetStringId()), false);
                if (mPaintRemoved) mPainting = false;
            }
            return true;
        }
    }
    return cTSUserToolGroundCursor::UnidentifiedSlot3(message);
}

// 0x6903f6
bool cTSUserToolTerrainPaint::Init(uint32_t argument)
{
    if (mInitialized) return true;
    if (!StaticsLoaded()) LoadStatics();
    ScopedRef world;
    AcquireWorldDBRef(&world);
    mWorld = static_cast<nTSWorld::cIWorldDB *>(world.mObject);
    mTiles.x0 = mWorld->GetMinX();
    mTiles.y0 = mWorld->GetMinY();
    mTiles.x1 = mWorld->GetMaxX() + 1;
    mTiles.y1 = mWorld->GetMaxY() + 1;
    mTerrain = mWorld->GetTerrain();
    mPaintVerticesPerTile = mTerrain->GetVerticesPerTile();
    mVertexStep = 1.0f / static_cast<float>(mPaintVerticesPerTile);
    mVerticesX = static_cast<int32_t>(mPaintVerticesPerTile) * mWorld->GetWidth();
    mVerticesY = static_cast<int32_t>(mPaintVerticesPerTile) * mWorld->GetHeight();
    cTSUserToolGroundCursor::Init(argument);
    InitBrush(mPaintVerticesPerTile, mTiles.x0, mTiles.y0, mTiles.x1, mTiles.y1);

    void *paint;
    reinterpret_cast<cIGZVariant *>(argument)->GetValVoidPtr(&paint);
    const auto *const name = static_cast<const char *>(paint);
    mLayer = mTerrain->GetPaintLayer(cRZString(name));
    mPaint = static_cast<cITSProductTerrainPaint *>(TSGlobals()->GetCatalog()->FindTerrainPaint(name));
    mBrushSize = 0;

    cRZAutoRefCount<cIGZTimerService> timer;
    QueryServiceInto<cGZTimerService::kServiceId, cIGZTimerService::kIid>(timer.AsPPVoid());
    mTimer = timer.Get();
    mRemoving = 0;
    mPainting = false;
    UpdateCursorEffect();
    mMessageIds.AddNotifications(MessageTarget(), nullptr);
    mInitialized = true;
    world.ReleaseObject();
    return true;
}

// 0x690dad
bool cTSUserToolTerrainPaint::Shutdown()
{
    if (!mInitialized) return true;
    mTerrain = nullptr;
    mWorld = nullptr;
    if (mRecord) {
        mRecord->Shutdown();
        mRecord = nullptr;
    }
    ShutdownBrush();
    cTSUserToolGroundCursor::Shutdown();
    mMessageIds.RemoveNotifications(MessageTarget(), nullptr);
    mInitialized = false;
    return true;
}

// 0x690e1b
void cTSUserToolTerrainPaint::UnidentifiedSlot11(uint32_t command)
{
    switch (static_cast<uint16_t>(command)) {
    case kCommandPaint:
        mRemoving = 0;
        UpdateAction();
        break;
    case kCommandRemove:
        mRemoving = 1;
        UpdateAction();
        break;
    }
    UpdateCursorEffect();
}

// 0x690867
void cTSUserToolTerrainPaint::UnidentifiedSlot13()
{
    if (mPainting) Paint(&mLastPos);
}

// 0x6903f0
uint32_t cTSUserToolTerrainPaint::UnidentifiedSlot15() { return kClassId; }

// 0x690054
void cTSUserToolTerrainPaint::OnActivateTool()
{
    cTSUserToolGroundCursor::OnActivateTool();
    ShowGrid(false);
}

// 0x6901f4
void cTSUserToolTerrainPaint::OnDeactivateTool()
{
    cTSUserToolGroundCursor::OnDeactivateTool();
    toolindicators::HideCost(this);
    ShowGrid(true);
}

// 0x690aad
void cTSUserToolTerrainPaint::UnidentifiedSlot55(GroundCursorPos *pos)
{
    const auto nearestVertex = [this](float at) {
        return static_cast<float>(terraintools::RoundToNearest(at / mVertexStep)) * mVertexStep;
    };
    const GroundCursorPos vertex{nearestVertex(pos->x), nearestVertex(pos->y), pos->level};
    PlaceCursorEffect(&vertex);
}

// 0x690658
void cTSUserToolTerrainPaint::UnidentifiedSlot56(GroundCursorPos *pos)
{
    if (pos->level != 0) {
        mErrors.Reset();
        terraintools::ReportNotOnTerrain(this, &mErrors, pos);
        return;
    }
    if (!mPainting) {
        mPainting = true;
        undorecords::Renew(mRecord, mUndoManager);
        mRecord->mTiles = mTiles;
        mRecord->mCostPerVertex = static_cast<float>(static_cast<int32_t>(mPaint->GetPrice())) / kVerticesPerPrice;
        const Point point{pos->x, pos->y};
        SetPosition(&point);
        Paint(pos);
        mLastPos = *pos;
    }
    UpdateCursorEffect();
    UnidentifiedSlot55(pos);
    terraintools::StartSound(terraintools::PaintSound());
}

// 0x6907fe
void cTSUserToolTerrainPaint::UnidentifiedSlot57(void *)
{
    toolindicators::HideCost(this);
    if (mRecord) {
        if (!mRecord->mVertices.empty()) {
            PushUndoable(mRecord.Get());
        } else {
            mRecord->Shutdown();
        }
        mRecord = nullptr;
    }
    mPainting = false;
    UpdateCursorEffect();
    terraintools::StopSound();
}

// 0x690797
void cTSUserToolTerrainPaint::UnidentifiedSlot58(GroundCursorPos *pos)
{
    if (!mPainting) return;
    UnidentifiedSlot55(pos);
    mLastPos = *pos;
    if (mTimer->GetTime() >= mNextTime) Paint(pos);
    if (mRecord) toolindicators::ShowCost(this, mRecord->GetTotalCost());
}

// 0x690609
void cTSUserToolTerrainPaint::SetPosition(const Point *point)
{
    cTSUserToolTerrainBrush::SetPosition(point);
    UpdateAction();
    SetBrushSize(mBrushSize);
    mBrush.mMask = BrushMask();
    mBrush.mThreshold = 0;
    mBrush.mAngle = 0.0f;
    mBrush.mStrength = BrushStrength();
}

uint8_t cTSUserToolTerrainPaint::PaintAmount(const Brush &brush)
{
    const int32_t above = brush.mSample - brush.mThreshold;
    return static_cast<uint8_t>(static_cast<int32_t>(static_cast<float>(above) * brush.mStrength));
}

// 0x69087d
bool cTSUserToolTerrainPaint::AddPaint(int32_t x, int32_t y, Brush *brush)
{
    if (!mCanPaint || brush->mSample <= brush->mThreshold) return false;
    WorldPoint at{0.0f, 0.0f, 0};
    mTerrain->GetVertexPosition(x, y, &at.x, &at.y);
    const WorldTile tile{terraintools::RoundDown(at.x), terraintools::RoundDown(at.y), 0};
    if (tile.x >= mTiles.x1 || tile.y >= mTiles.y1 || tile.x < mTiles.x0 || tile.y < mTiles.y0) return false;
    // Under a floor, or where the ground a Sim walks on is not the terrain, there is nothing to paint.
    if (mTerrain->GetHeightAt(at.x, at.y) > static_cast<float>(worldheights::GroundHeightAt(&at)) ||
        mWorld->HasFloor(&tile, kWholeTile, true)) {
        ReportError(terraintools::kErrorNotOnTerrain, &tile);
        return false;
    }
    return mRecord->AddPaint(mLayer, x, y, PaintAmount(*brush), kReduceOthers, &mCanPaint);
}

// 0x690a53
bool cTSUserToolTerrainPaint::RemovePaint(int32_t x, int32_t y, Brush *brush)
{
    if (!mCanPaint || brush->mSample <= brush->mThreshold) return false;
    return mRecord->ReducePaint(x, y, PaintAmount(*brush), &mCanPaint);
}

// 0x69007d
void cTSUserToolTerrainPaint::ReportError(int32_t code, const WorldTile *tile)
{
    if (code != terraintools::kErrorNotOnTerrain || mErrorReported) return;
    mErrors.Add(ObjectPlacement::SnapErrorReport(code, ObjectPlacement::kOnGround, *tile));
    mErrorReported = true;
}

// 0x6901dd
void cTSUserToolTerrainPaint::ResetErrors()
{
    mErrors.Reset();
    mErrorReported = false;
}

// 0x6900dd
void cTSUserToolTerrainPaint::Paint(const GroundCursorPos *pos)
{
    if (!mPainting) return;
    mCanPaint = true;
    RemoveAllTooltips();
    ResetErrors();
    if (pos->level != 0) {
        terraintools::ReportNotOnTerrain(this, &mErrors, pos);
        return;
    }
    const Point point{pos->x, pos->y};
    ApplyAt(&point);
    mNextTime = mTimer->GetTime() + StampInterval();
    if (mRecord) mRecord->UpdateScene(&mBrush.mTouched);
    if (!mCanPaint) ShowErrorTooltip(false);
    if (!HasTouched() && !mErrors.Reports().empty()) UserToolBuyBuildHelpers::ShowSnapErrors(this, &mErrors, 1);
}

// 0x690d29
void cTSUserToolTerrainPaint::UpdateAction()
{
    mBrush.mAction = mRemoving == 1 ? &cTSUserToolTerrainBrush::RemovePaint : &cTSUserToolTerrainBrush::AddPaint;
}

// 0x690d41
void cTSUserToolTerrainPaint::SetBrushSize(uint32_t size)
{
    mBrushSize = std::min(size, kBrushSizes - 1);
    mBrush.mSize = static_cast<float>(mBrushSize) * 4.5f + 1.0f;
    SetCursorEffectScale(kCursorScales[mBrushSize]);
}

// 0x690e99 (the names are at 0x1027328-0x1027330, never written)
void cTSUserToolTerrainPaint::UpdateCursorEffect()
{
    ReplaceCursorEffect(!mPainting ? "terrainPaintInactive" : mRemoving == 1 ? "terrainPaintRemove" : "terrainPaintAdd");
    SetCursorEffectScale(kCursorScales[mBrushSize]);
}
