#include "ts/cTSUserToolPlaceNewLot.h"

#include "app/AppInit.h"
#include "game/vtable.h"
#include "gz/cDraw2D.h"
#include "gz/cGZAny.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/RZTextParse.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZFile.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZString.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNHoodTerrain.h"
#include "ts/cTSNeighborhood.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSWinSceneGraph.h"

#include <cmath>
#include <list>
#include <new>

namespace {

constexpr uint32_t kMsgCancelToolTrigger = 0x8ca297e2u;
constexpr uint32_t kMsgRotateLot = 0xacb3a629u;
constexpr uint32_t kMsgPlaceNewShutdown = 0x2d790fbdu;
constexpr uint32_t kTunableDirOptionId = 0x4c9faa54u;
constexpr uint32_t kFlagBeachLot = 0x80u;
constexpr uint32_t kLotPresetCount = 20u;
constexpr uint32_t kBeachPresetFirst = 16u;
constexpr uint32_t kBeachPresetLast = 19u;
constexpr uint32_t kOccupantMaskRoads = 2u;
constexpr float kHeightSnapStep = 0.1875f;
constexpr float kSmoothingStrength = 0.2f;

constexpr int32_t kLotWidths[kLotPresetCount] = {
    2, 3, 4, 3, 4, 5, 3, 5, 4, 5,
    2, 5, 1, 4, 3, 2, 5, 5, 5, 5,
}; // 0xdeae98

constexpr int32_t kLotDepths[kLotPresetCount] = {
    3, 3, 3, 4, 4, 3, 5, 4, 5, 5,
    2, 6, 3, 2, 2, 5, 3, 4, 5, 6,
}; // 0xdeaee8

using GZStringList = std::list<GZString, GZServiceAllocator<GZString>>;

class cIPlaceNewLotPresetView : public vtable_detail::Pad<78> {
public:
    virtual const uint32_t *GetLotSizePreset() = 0; // slot 78 (+0x138)
};

class cIPlaceNewLotServiceView : public vtable_detail::Pad<11> {
public:
    virtual cIGZUnknown *GetPendingLotDialog() = 0; // slot 11 (+0x2c)
};

class cIPlaceNewLotDialogView : public vtable_detail::Pad<4> {
public:
    virtual bool HasPendingLot() = 0;             // slot 4 (+0x10)
    virtual void GetLotName(cIGZString *out) = 0; // slot 5 (+0x14)
    virtual uint32_t GetLotType() = 0;            // slot 6 (+0x18)
};

class cIOccupantMgrRoadCollectView : public vtable_detail::Pad<10> {
public:
    virtual bool CollectOccupantsInRect(const int32_t *rect, uint32_t flags, PlaceLotRefVector *outVec) = 0; // slot 10 (+0x28)
};

} // namespace

// 0x6abee3
cTSUserToolPlaceNewLot::cTSUserToolPlaceNewLot()
    : mPlaceNewInitialized(false),
      mRotation(0),
      mPlacementRect{0, 0, 0, 0},
      mDraggingRotation(false),
      mPlacingLot(false)
{
    mShowCursor = false;
}

// 0x6abf3f
cTSUserToolPlaceNewLot::~cTSUserToolPlaceNewLot()
{
    cTSUserToolPlaceNewLot::Shutdown();
}

// 0x6abf8c
cTSUserToolPlaceNewLot *__cdecl cTSUserToolPlaceNewLot::Create()
{
    return new cTSUserToolPlaceNewLot();
}

// folded 0x6ac530 (not hooked)
bool cTSUserToolPlaceNewLot::QueryInterface(uint32_t iid, void **out)
{
    if (iid == cITSPlaceNewLot::kIid) {
        *out = static_cast<cITSPlaceNewLot *>(this);
        AddRef();
        return true;
    }
    return cTSNHoodUserToolBase::QueryInterface(iid, out);
}

// 0x6abfdc
bool cTSUserToolPlaceNewLot::Init(uint32_t a1)
{
    cTSUserToolPlaceLotBase::Init(a1);
    if (!ts2_rva_10dd190) {
        LoadSmoothingTunables();
    }
    SetLotToolDisabled(true);

    uint32_t preset = 0;
    if (a1 != 0) {
        const uint32_t *const presetPtr =
            As<cIPlaceNewLotPresetView>(reinterpret_cast<cIGZUnknown *>(a1))->GetLotSizePreset();
        preset = *presetPtr;
        if (preset >= kLotPresetCount) {
            return false;
        }
    }

    mBeachLot = (preset >= kBeachPresetFirst && preset <= kBeachPresetLast);
    mRotation = 0;
    mLotWidth = kLotWidths[preset];
    mLotDepth = kLotDepths[preset];
    mDraggingRotation = false;
    mPlaceNewInitialized = true;
    return true;
}

// 0x6ac795
bool cTSUserToolPlaceNewLot::Shutdown()
{
    if (mPlaceNewInitialized) {
        PostNeighborhoodMessage(kMsgPlaceNewShutdown, 0, 0, 0);
        ClearPreviewScene();
        SetLotToolDisabled(false);
        cTSUserToolPlaceLotBase::Shutdown();
        mPlaceNewInitialized = false;
    }
    return true;
}

// 0x6ac10d
uint32_t cTSUserToolPlaceNewLot::UnidentifiedSlot10(uint32_t a1, uint32_t a2)
{
    if (static_cast<uint8_t>(a2) != 0) {
        return 1;
    }
    auto *const msg = reinterpret_cast<cIGZMessage2Standard *>(a1);
    if (msg == nullptr) {
        return 0;
    }
    const uint32_t msgType = msg->GetType();
    if (msgType == kMsgCancelToolTrigger) {
        cTSUserToolPlaceLotHelpers::CancelTool(this);
        return 1;
    }
    if (msgType == kMsgRotateLot) {
        const int32_t delta = static_cast<int32_t>(msg->GetData1());
        const int32_t step = (delta > 0) ? 1 : 3;
        const int32_t nextRot = (mRotation + step) % 4;
        static_cast<cITSPlaceNewLot *>(this)->SetLotRotation(nextRot);
        return 1;
    }
    return 0;
}

// 0x6abfc1
uint32_t cTSUserToolPlaceNewLot::UnidentifiedSlot15()
{
    return kClassId;
}

// 0x6ac182
void cTSUserToolPlaceNewLot::OnLeftDown(const float *worldXY)
{
    mDragStartWorldXY[0] = worldXY[0];
    mDragStartWorldXY[1] = worldXY[1];
    mDraggingRotation = true;
}

// 0x6ac238
void cTSUserToolPlaceNewLot::OnLeftUp(const float *)
{
    mDraggingRotation = false;
    if (mSceneGraphWin != nullptr) {
        mSceneGraphWin->SetCursor(1);
    }
    if (!static_cast<cITSPlaceNewLot *>(this)->CanPlaceNewLot()) {
        return;
    }
    mPlacingLot = true;
    ScopedRef uiMgrRef;
    uiMgrRef.AcquireUIServiceManagerRef();
    if (uiMgrRef.mObject != nullptr) {
        auto *const uiMgr = static_cast<cITSUIServiceManager *>(uiMgrRef.mObject);
        cIGZUnknown *const svc2 = uiMgr->GetService2();
        if (svc2 != nullptr) {
            auto *const dialog = As<cIPlaceNewLotDialogView>(
                As<cIPlaceNewLotServiceView>(svc2)->GetPendingLotDialog());
            if (dialog != nullptr && dialog->HasPendingLot()) {
                ClearPreviewScene();
                cRZString name;
                dialog->GetLotName(&name);
                const uint32_t lotType = dialog->GetLotType();
                static_cast<cITSPlaceNewLot *>(this)->PlaceNewLot(name.AsInterface(), lotType);
                cTSUserToolPlaceLotHelpers::CancelTool(this);
            }
        }
    }
    mPlacingLot = false;
    uiMgrRef.ReleaseObject();
}

// 0x6ac1ee
void cTSUserToolPlaceNewLot::OnHoverMove(const float *worldXY)
{
    int32_t tileX = 0;
    int32_t tileY = 0;
    WorldToTile(worldXY, &tileX, &tileY);
    if (IsValidTile(static_cast<uint32_t>(tileX), static_cast<uint32_t>(tileY))) {
        static_cast<cITSPlaceNewLot *>(this)->SetLotOrigin(tileX, tileY);
    }
    if (mSceneGraphWin != nullptr) {
        mSceneGraphWin->SetCursor(0x19);
    }
}

// 0x6ac1a1
void cTSUserToolPlaceNewLot::OnDragMove(const float *worldXY)
{
    if (!mDraggingRotation) {
        if (mSceneGraphWin != nullptr) {
            mSceneGraphWin->SetCursor(0x1a);
        }
        return;
    }
    uint32_t orientation = 0;
    if (cTSUserToolPlaceLotHelpers::ComputeDragOrientation(mDragStartWorldXY, worldXY, &orientation)) {
        static_cast<cITSPlaceNewLot *>(this)->SetLotRotation(static_cast<int32_t>(orientation));
        cTSUserToolPlaceLotHelpers::SetRotationCursor(this, orientation);
    }
}

// 0x6ac753
void cTSUserToolPlaceNewLot::SetLotOrigin(int32_t tileX, int32_t tileY)
{
    if (!mPlacingLot) {
        mTileX = tileX;
        mTileY = tileY;
        UpdatePlacementPreview();
    }
}

// 0x6ac775
void cTSUserToolPlaceNewLot::SetLotRotation(int32_t rotation)
{
    if (!mPlacingLot && mRotation != rotation) {
        mRotation = rotation;
        UpdatePlacementPreview();
    }
}

// 0x6ac073
bool cTSUserToolPlaceNewLot::CanPlaceNewLot()
{
    if (!cTSUserToolPlaceLotHelpers::CanPlaceLot(this, mPlacementRect, nullptr, mBeachLot)) {
        return false;
    }
    PlaceLotRefVector occupants;
    const bool hasRoad =
        As<cIOccupantMgrRoadCollectView>(mOccupantMgr)->CollectOccupantsInRect(mLotRect, kOccupantMaskRoads,
                                                                               &occupants);
    return !hasRoad;
}

// 0x6ac317
bool cTSUserToolPlaceNewLot::PlaceNewLot(const cIGZString *name, uint32_t lotType)
{
    cITSNHoodTerrain *const terrain = TSGlobals()->GetNeighborhoodTerrain();
    cRZAutoRefCount<cITSLotInfo> lot;
    if ((GZCOM()->GetClassObject(cTSLotInfo::kClassId, cTSLotInfo::kInterfaceId, lot.AsPPVoid()) & 0xffu) == 0) {
        return false;
    }

    auto *const baseLotInfo = static_cast<cITSBaseLotInfo *>(lot->GetBaseLotInfo());
    cGZRect rect{};
    GetPlacementRect(&rect);
    cTSUserToolPlaceLotHelpers::RemoveRemovableOccupants(this, &rect.left);
    AlignLotEdges(&rect.left, false);

    int32_t firstEdge = -1;
    for (int32_t i = 0; i < 4; ++i) {
        const bool enabled = mEdgeEnabled[i];
        baseLotInfo->SetRoadOnSide(static_cast<uint32_t>(i), enabled);
        if (firstEdge < 0 && enabled) {
            firstEdge = i;
        }
    }
    if (firstEdge < 0) {
        return false;
    }

    baseLotInfo->SetRotation(static_cast<uint8_t>(firstEdge));
    lot->SetRotation(static_cast<uint8_t>(firstEdge));
    const float edgeHeight = cTSUserToolPlaceLotHelpers::GetEdgeHeight(this, firstEdge);
    lot->SetElevation(edgeHeight);
    baseLotInfo->SetRoadHeight(edgeHeight);
    AlignSurroundingEdgeOccupants(&rect.left, firstEdge, edgeHeight);

    if (mBeachLot) {
        baseLotInfo->MarkChanged(kFlagBeachLot);
        cTSUserToolPlaceLotHelpers::FlattenBeachEdge(this, &rect.left, firstEdge);
    }

    cTSUserToolPlaceLotHelpers::SnapRoadsInRect(this, &rect.left);
    terrain->SlopeRect(&rect.left, ts2_rva_102a558, static_cast<int32_t>(ts2_rva_102a55c), kSmoothingStrength, 1u);
    SnapTerrainRectHeights(&rect.left);

    baseLotInfo->SetSize(rect.right - rect.left, rect.bottom - rect.top);
    baseLotInfo->SetLotType(lotType);
    baseLotInfo->SetName(*name);
    lot->SetOrigin(rect.left, rect.top);
    baseLotInfo->ClearFlags(1u);

    cTSUserToolPlaceLotHelpers::UpdateLotTerrainType(this, lot.Get());
    mPlaceNeighborhood->AddLot(lot.Get());
    return true;
}

// 0x6ac568
void __cdecl cTSUserToolPlaceNewLot::LoadSmoothingTunables()
{
    cRZString value;
    cRZIniFile ini;
    cRZString path;
    GZStringList dirs;
    appinit::GetAppOptionList(kTunableDirOptionId, &dirs, 1, 0, -1);

    for (const GZString &dir : dirs) {
        path.mString.assign(dir.c_str());
        if (!cRZFile::PathExists(path)) {
            continue;
        }
        ini.SetPath(path);
        const cRZString section("SmoothingUnderNewLot");
        const cRZString talusKey("SmoothingTalusAngle");
        if (ini.GetString(section, talusKey, &value)) {
            ts2_rva_102a558 = static_cast<float>(rztext::ParseDouble(value.Data()));
        }
        const cRZString passesKey("NumberOfSmoothingPasses");
        if (ini.GetString(section, passesKey, &value)) {
            ts2_rva_102a55c = StringKeyParser::ParseNumber(value.Data());
        }
    }

    ts2_rva_10dd190 = true;
}

// 0x6ac7dd
void cTSUserToolPlaceNewLot::UpdatePlacementPreview()
{
    const bool oddRot = (mRotation & 1) != 0;
    const int32_t spanX = oddRot ? mLotDepth : mLotWidth;
    const int32_t spanY = oddRot ? mLotWidth : mLotDepth;

    mLotRect[0] = mTileX;
    mLotRect[1] = mTileY;
    mLotRect[2] = mTileX + spanX;
    mLotRect[3] = mTileY + spanY;

    mPlacementRect[0] = mLotRect[0];
    mPlacementRect[1] = mLotRect[1];
    mPlacementRect[2] = mLotRect[2];
    mPlacementRect[3] = mLotRect[3];

    switch (mRotation) {
    case 0:
        --mPlacementRect[0];
        break;
    case 1:
        ++mPlacementRect[3];
        break;
    case 2:
        ++mPlacementRect[2];
        break;
    case 3:
        --mPlacementRect[1];
        break;
    default:
        break;
    }

    bool edgeFlags[4] = {};
    if (mRotation >= 0 && mRotation < 4) {
        edgeFlags[mRotation] = true;
    }

    ClearPreviewScene();
    const bool valid = static_cast<cITSPlaceNewLot *>(this)->CanPlaceNewLot();
    const cGZRect gzRect{mPlacementRect[0], mPlacementRect[1], mPlacementRect[2], mPlacementRect[3]};
    cTSUserToolPlaceLotHelpers::UpdatePreviewScene(this, &gzRect, valid, edgeFlags, true,
                                                   static_cast<uint32_t>(mRotation));
}

// folded 0x6abfc7 (cGZWinOutline::vf15, not hooked)
void cTSUserToolPlaceNewLot::GetPlacementRect(cGZRect *outRect) const
{
    outRect->left = mPlacementRect[0];
    outRect->top = mPlacementRect[1];
    outRect->right = mPlacementRect[2];
    outRect->bottom = mPlacementRect[3];
}

// ---- Adapters ---------------------------------------------------------------------------------------------------

cTSUserToolPlaceNewLot *__fastcall cTSUserToolPlaceNewLotAdapters::Construct(cTSUserToolPlaceNewLot *self, void *)
{
    return new (self) cTSUserToolPlaceNewLot();
}

void __fastcall cTSUserToolPlaceNewLotAdapters::Destruct(cTSUserToolPlaceNewLot *self, void *)
{
    self->cTSUserToolPlaceNewLot::~cTSUserToolPlaceNewLot();
}

cTSUserToolPlaceNewLot *__fastcall cTSUserToolPlaceNewLotAdapters::DeletingDestructor(cTSUserToolPlaceNewLot *self,
                                                                                      void *, uint32_t flags)
{
    self->cTSUserToolPlaceNewLot::~cTSUserToolPlaceNewLot();
    if (flags & 1) ::operator delete(self, sizeof(cTSUserToolPlaceNewLot));
    return self;
}

bool __fastcall cTSUserToolPlaceNewLotAdapters::Init(cTSUserToolPlaceNewLot *self, void *, uint32_t a1)
{
    return self->cTSUserToolPlaceNewLot::Init(a1);
}

bool __fastcall cTSUserToolPlaceNewLotAdapters::Shutdown(cTSUserToolPlaceNewLot *self, void *)
{
    return self->cTSUserToolPlaceNewLot::Shutdown();
}

uint32_t __fastcall cTSUserToolPlaceNewLotAdapters::UnidentifiedSlot10(cTSUserToolPlaceNewLot *self, void *,
                                                                       uint32_t a1, uint32_t a2)
{
    return self->cTSUserToolPlaceNewLot::UnidentifiedSlot10(a1, a2);
}

uint32_t __fastcall cTSUserToolPlaceNewLotAdapters::UnidentifiedSlot15(cTSUserToolPlaceNewLot *self, void *)
{
    return self->cTSUserToolPlaceNewLot::UnidentifiedSlot15();
}

void __fastcall cTSUserToolPlaceNewLotAdapters::OnLeftDown(cTSUserToolPlaceNewLot *self, void *, const float *worldXY)
{
    self->cTSUserToolPlaceNewLot::OnLeftDown(worldXY);
}

void __fastcall cTSUserToolPlaceNewLotAdapters::OnLeftUp(cTSUserToolPlaceNewLot *self, void *, const float *worldXY)
{
    self->cTSUserToolPlaceNewLot::OnLeftUp(worldXY);
}

void __fastcall cTSUserToolPlaceNewLotAdapters::OnHoverMove(cTSUserToolPlaceNewLot *self, void *, const float *worldXY)
{
    self->cTSUserToolPlaceNewLot::OnHoverMove(worldXY);
}

void __fastcall cTSUserToolPlaceNewLotAdapters::OnDragMove(cTSUserToolPlaceNewLot *self, void *, const float *worldXY)
{
    self->cTSUserToolPlaceNewLot::OnDragMove(worldXY);
}

void __fastcall cTSUserToolPlaceNewLotAdapters::SetLotOrigin(cITSPlaceNewLot *face, void *, int32_t tileX,
                                                             int32_t tileY)
{
    static_cast<cTSUserToolPlaceNewLot *>(face)->cTSUserToolPlaceNewLot::SetLotOrigin(tileX, tileY);
}

void __fastcall cTSUserToolPlaceNewLotAdapters::SetLotRotation(cITSPlaceNewLot *face, void *, int32_t rotation)
{
    static_cast<cTSUserToolPlaceNewLot *>(face)->cTSUserToolPlaceNewLot::SetLotRotation(rotation);
}

bool __fastcall cTSUserToolPlaceNewLotAdapters::CanPlaceNewLot(cITSPlaceNewLot *face, void *)
{
    return static_cast<cTSUserToolPlaceNewLot *>(face)->cTSUserToolPlaceNewLot::CanPlaceNewLot();
}

bool __fastcall cTSUserToolPlaceNewLotAdapters::PlaceNewLot(cITSPlaceNewLot *face, void *, const cIGZString *name,
                                                            uint32_t lotType)
{
    return static_cast<cTSUserToolPlaceNewLot *>(face)->cTSUserToolPlaceNewLot::PlaceNewLot(name, lotType);
}

void __fastcall cTSUserToolPlaceNewLotAdapters::UpdatePlacementPreview(cTSUserToolPlaceNewLot *self, void *)
{
    self->cTSUserToolPlaceNewLot::UpdatePlacementPreview();
}
