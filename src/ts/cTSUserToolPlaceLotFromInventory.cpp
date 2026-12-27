#include "ts/cTSUserToolPlaceLotFromInventory.h"

#include "game/vtable.h"
#include "gz/cDraw2D.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "rz/cTSIniFile.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSFamily.h"
#include "ts/cTSLotCatalog.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighborhood.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSWinSceneGraph.h"

#include <cstdlib>
#include <new>

namespace {

constexpr uint32_t kMsgPlaceInvShutdown = 0x6d6ac01fu;
constexpr uint32_t kMsgCancelToolTrigger = 0x8ca297e2u;
constexpr uint32_t kMsgRotateLot = 0xacb3a629u;
constexpr uint32_t kMsgCatalogChanged = 0xec06fdd1u;
constexpr uint32_t kFlagBeachLot = 0x80u;
constexpr uint32_t kFlagPlacedLotReady = 0x100u;
constexpr uint32_t kFlagDirtyCatalogType = 0x10u;
constexpr int32_t kDefaultLotSpan = 6;
constexpr int32_t kPreviewParkOffset = 20;
constexpr int32_t kMaxUniqueNameTries = 1000;
constexpr int32_t kPlacingDelayThreshold = 4;
constexpr uint32_t kCursorDefault = 1u;
constexpr uint32_t kCursorBusy = 0xfu;
constexpr const char *kUniqueNameFmt = "%s_%03d";

class cIPlaceInvInitParamView : public vtable_detail::Pad<56> {
public:
    virtual void GetParamString(cRZString *out, uint32_t a1, uint32_t a2) = 0; // slot 56 (+0xe0)
};

class cIPlaceInvUIServiceView : public vtable_detail::Pad<12> {
public:
    virtual cIGZUnknown *GetLotNameDialog() = 0; // slot 12 (+0x30)
};

class cIPlaceInvNameDialogView : public vtable_detail::Pad<4> {
public:
    virtual void SetDefaultName(const cIGZString *name) = 0; // slot 4 (+0x10)
    virtual bool ShowConfirmDialog() = 0;                    // slot 5 (+0x14)
    virtual void GetLotName(cIGZString *out) = 0;            // slot 6 (+0x18)
};

} // namespace

// 0x6ac8b8
cTSUserToolPlaceLotFromInventory::cTSUserToolPlaceLotFromInventory()
    : mPlaceInvInitialized(false),
      mPlacementValid(false),
      mDraggingRotation(false),
      mPlacingDelayActive(false),
      mPlacingDelayTicks(0),
      mPlacingLot(false),
      mPermanentList(false),
      mHasFamily(false),
      mBaseLotInfo(nullptr),
      mLotCatalog(nullptr),
      mPreviewLot(nullptr)
{
}

// 0x6ac931
cTSUserToolPlaceLotFromInventory::~cTSUserToolPlaceLotFromInventory()
{
    cTSUserToolPlaceLotFromInventory::Shutdown();
    if (mPreviewLot != nullptr) {
        mPreviewLot->Release();
    }
    if (mLotCatalog != nullptr) {
        mLotCatalog->Release();
    }
    if (mBaseLotInfo != nullptr) {
        mBaseLotInfo->Release();
    }
}

// 0x6acb51
cTSUserToolPlaceLotFromInventory *__cdecl cTSUserToolPlaceLotFromInventory::Create()
{
    return new cTSUserToolPlaceLotFromInventory();
}

// folded 0x6ac530 (not hooked)
bool cTSUserToolPlaceLotFromInventory::QueryInterface(uint32_t iid, void **out)
{
    if (iid == cITSPlaceNewLot::kIid) {
        *out = static_cast<cITSPlaceNewLot *>(this);
        AddRef();
        return true;
    }
    return cTSNHoodUserToolBase::QueryInterface(iid, out);
}

// 0x6acca9
bool cTSUserToolPlaceLotFromInventory::Init(uint32_t a1)
{
    cTSUserToolPlaceLotBase::Init(a1);
    if (a1 != 0) {
        cRZString param;
        As<cIPlaceInvInitParamView>(reinterpret_cast<cIGZUnknown *>(a1))->GetParamString(&param, 0, 0x20);

        cRZString indexToken;
        reinterpret_cast<cRZStringTokenizer *>(&param)->NextToken(';', &indexToken);
        mCatalogIndex = static_cast<uint32_t>(std::atoi(indexToken.Data()));
        mPermanentList = param.IsEqual("1", 0xffffffffu, true);

        cITSGlobals *const globals = TSGlobals();
        if (globals != nullptr) {
            reinterpret_cast<RZUnknownSlot *>(&mLotCatalog)->Assign(globals->GetLotCatalog());
            if (mLotCatalog != nullptr) {
                cRZAutoRefCount<cITSLotCatalogEntry> entry(
                    mLotCatalog->GetLot(mPermanentList, mCatalogIndex));
                if (entry.Get() != nullptr) {
                    mHasFamily = (entry->GetFamily() != nullptr);
                    reinterpret_cast<RZUnknownSlot *>(&mBaseLotInfo)->Assign(entry->GetBaseLotInfo());
                    if (mBaseLotInfo != nullptr) {
                        mBaseLotInfo->GetSize(&mLotWidth, &mLotDepth);
                        if (mLotWidth == 0 && mLotDepth == 0) {
                            mLotWidth = kDefaultLotSpan;
                            mLotDepth = kDefaultLotSpan;
                        }
                        CreatePreviewLot();
                        SetLotToolDisabled(true);
                    }
                }
            }
        }
    }
    mDraggingRotation = false;
    mPlaceInvInitialized = true;
    return true;
}

// 0x6ad52a
bool cTSUserToolPlaceLotFromInventory::Shutdown()
{
    if (mPlaceInvInitialized) {
        PostNeighborhoodMessage(kMsgPlaceInvShutdown, 0, 0, 0);
        if (mPreviewLot != nullptr) {
            RemovePreviewLot();
        }
        ClearPreviewScene();
        SetLotToolDisabled(false);
        reinterpret_cast<RZUnknownSlot *>(&mLotCatalog)->Assign(nullptr);
        reinterpret_cast<RZUnknownSlot *>(&mBaseLotInfo)->Assign(nullptr);
        mPlaceInvInitialized = false;
        cTSUserToolPlaceLotBase::Shutdown();
    }
    return true;
}

// 0x6acefa
uint32_t cTSUserToolPlaceLotFromInventory::UnidentifiedSlot10(uint32_t a1, uint32_t a2)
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
        if (mPreviewLot != nullptr) {
            const int32_t delta = static_cast<int32_t>(msg->GetData1());
            const int32_t step = (delta > 0) ? 1 : 3;
            const int32_t nextRot = (mRotation + step) % 4;
            SetLotRotation(nextRot);
        }
        return 1;
    }
    return 0;
}

// 0x6ad172
void cTSUserToolPlaceLotFromInventory::UnidentifiedSlot13()
{
    if (mPlacingDelayActive) {
        ++mPlacingDelayTicks;
        if (mPlacingDelayTicks >= kPlacingDelayThreshold) {
            mPlacingDelayActive = false;
            ClearPreviewScene();
            cTSUserToolPlaceLotHelpers::CancelTool(this);
            if (mSceneGraphWin != nullptr) {
                mSceneGraphWin->SetCursor(kCursorDefault);
            }
        }
    }
}

// 0x6acb86
uint32_t cTSUserToolPlaceLotFromInventory::UnidentifiedSlot15()
{
    return kClassId;
}

// 0x6acf71
void cTSUserToolPlaceLotFromInventory::OnLeftDown(const float *worldXY)
{
    if (!mPlacingDelayActive) {
        mDraggingRotation = true;
        mDragStartWorldXY[0] = worldXY[0];
        mDragStartWorldXY[1] = worldXY[1];
    }
}

// 0x6ad047
void cTSUserToolPlaceLotFromInventory::OnLeftUp(const float *)
{
    if (mPlacingDelayActive) {
        return;
    }
    if (mSceneGraphWin != nullptr) {
        mSceneGraphWin->SetCursor(kCursorDefault);
    }
    mDraggingRotation = false;
    if (mPlaceNeighborhood == nullptr || mPreviewLot == nullptr || mBaseLotInfo == nullptr) {
        return;
    }
    if (!static_cast<cITSPlaceNewLot *>(this)->CanPlaceNewLot()) {
        return;
    }

    mPlacingLot = true;
    ScopedRef uiMgrRef;
    uiMgrRef.AcquireUIServiceManagerRef();
    auto *const uiMgr = static_cast<cITSUIServiceManager *>(uiMgrRef.mObject);
    auto *const svc2 = As<cIPlaceInvUIServiceView>(uiMgr->GetService2());
    auto *const dialog = As<cIPlaceInvNameDialogView>(svc2->GetLotNameDialog());

    cRZString defaultName;
    if (GenerateUniqueLotName(&defaultName)) {
        dialog->SetDefaultName(&defaultName);
        if (dialog->ShowConfirmDialog()) {
            mPlacingDelayActive = true;
            mPlacingDelayTicks = 0;
            if (mSceneGraphWin != nullptr) {
                mSceneGraphWin->SetCursor(kCursorBusy);
            }
            cRZString confirmedName;
            dialog->GetLotName(&confirmedName);
            PlaceInventoryLot(&confirmedName);
        }
    }

    mPlacingLot = false;
    uiMgrRef.ReleaseObject();
}

// 0x6acfeb
void cTSUserToolPlaceLotFromInventory::OnHoverMove(const float *worldXY)
{
    if (mPlacingDelayActive || mPlacingLot || mPreviewLot == nullptr) {
        return;
    }
    int32_t tileX = 0;
    int32_t tileY = 0;
    WorldToTile(worldXY, &tileX, &tileY);
    if (IsValidTile(static_cast<uint32_t>(tileX), static_cast<uint32_t>(tileY))) {
        static_cast<cITSPlaceNewLot *>(this)->SetLotOrigin(tileX, tileY);
    }
}

// 0x6acf99
void cTSUserToolPlaceLotFromInventory::OnDragMove(const float *worldXY)
{
    if (mPlacingDelayActive || mPlacingLot || !mDraggingRotation) {
        return;
    }
    uint32_t orientation = 0;
    if (cTSUserToolPlaceLotHelpers::ComputeDragOrientation(mDragStartWorldXY, worldXY, &orientation)) {
        SetLotRotation(static_cast<int32_t>(orientation));
        cTSUserToolPlaceLotHelpers::SetRotationCursor(this, orientation);
    }
}

// 0x6ad4e0
void cTSUserToolPlaceLotFromInventory::SetLotOrigin(int32_t tileX, int32_t tileY)
{
    if (!mPlacingLot) {
        mTileX = tileX;
        mTileY = tileY;
        const int32_t pos[2] = {mTileX, mTileY};
        cTSUserToolPlaceLotHelpers::PostLotPlacementMessage(
            static_cast<uint32_t>(mPreviewLot->GetLotNumber()), pos, false);
        UpdatePlacementPreview();
    }
}

// 0x6ad49d (also reached via +0xe8 slot 6 thunk 0x6ad51f)
void cTSUserToolPlaceLotFromInventory::SetLotRotation(int32_t rotation)
{
    if (!mPlacingLot && mPreviewLot != nullptr && mRotation != rotation) {
        mRotation = rotation;
        cTSUserToolPlaceLotHelpers::PostMoveLotMessage(
            static_cast<uint32_t>(mPreviewLot->GetLotNumber()), static_cast<uint32_t>(rotation), false);
        UpdatePlacementPreview();
    }
}

// 0x6ace49
bool cTSUserToolPlaceLotFromInventory::CanPlaceNewLot()
{
    if (mBaseLotInfo == nullptr) {
        return false;
    }
    int32_t rect[4] = {};
    ComputePlacementRect(rect);
    const bool allowWater = mBaseLotInfo->HasFlags(kFlagBeachLot);
    if (!cTSUserToolPlaceLotHelpers::CanPlaceLot(this, rect, mPreviewLot, allowWater)) {
        return false;
    }
    const int32_t relRot = (mRotation - static_cast<int32_t>(mBaseLotInfo->GetRotation()) + 4) % 4;
    for (int32_t i = 0; i < 4; ++i) {
        const bool hasRoad = mBaseLotInfo->HasRoadOnSide(static_cast<uint32_t>(i));
        const int32_t edgeIdx = (i + relRot) % 4;
        if (hasRoad != mEdgeEnabled[edgeIdx]) {
            return false;
        }
    }
    return cTSUserToolPlaceLotHelpers::CheckAndApplyLotHeights(this, 0, mBaseLotInfo, mTileX, mTileY, mRotation, true);
}

// 0x6ad1ab
bool cTSUserToolPlaceLotFromInventory::PlaceNewLot(const cIGZString *name, uint32_t)
{
    mPlacingLot = true;
    const bool placed = PlaceInventoryLot(name);
    ClearPreviewScene();
    cTSUserToolPlaceLotHelpers::CancelTool(this);
    mPlacingLot = false;
    return placed;
}

// 0x6ac9cd
void cTSUserToolPlaceLotFromInventory::CreatePreviewLot()
{
    if (mPreviewLot != nullptr || mLotCatalog == nullptr || mBaseLotInfo == nullptr) {
        return;
    }
    cRZAutoRefCount<cITSFamily> family;
    ifaces::cITSLotInfo *rawPreviewLot = nullptr;
    const bool ok = mLotCatalog->PlaceLot(mPermanentList, !mHasFamily, mCatalogIndex, true, &rawPreviewLot,
                                          family.AsOut());
    mPreviewLot = reinterpret_cast<cITSLotInfo *>(rawPreviewLot);
    if (!ok) {
        return;
    }
    mPreviewLot->SetBaseLotInfo(mBaseLotInfo->Clone());

    cRZString candidateName;
    for (int32_t i = 0; i < kMaxUniqueNameTries; ++i) {
        const char *const baseName = mBaseLotInfo->GetName()->ToChar();
        candidateName.Sprintf(kUniqueNameFmt, baseName, i);
        if (mPlaceNeighborhood->FindLotByName(&candidateName) == nullptr) {
            static_cast<cITSBaseLotInfo *>(mPreviewLot->GetBaseLotInfo())->SetName(candidateName);
            mRotation = static_cast<int32_t>(mBaseLotInfo->GetRotation());
            mPreviewLot->SetRotation(static_cast<uint8_t>(mRotation));
            mTileX = static_cast<int32_t>(mPlaceNeighborhood->GetWidth()) + kPreviewParkOffset;
            mTileY = static_cast<int32_t>(mPlaceNeighborhood->GetHeight()) + kPreviewParkOffset;
            mPlacementValid = false;
            mPreviewLot->SetOrigin(mTileX, mTileY);
            mPlaceNeighborhood->AddLot(mPreviewLot);
            break;
        }
    }
}

// 0x6acb8c
bool cTSUserToolPlaceLotFromInventory::GenerateUniqueLotName(cRZString *outName)
{
    cRZString baseName(*mBaseLotInfo->GetName());
    outName->mString.assign(baseName.mString);
    for (int32_t i = 0; i < kMaxUniqueNameTries; ++i) {
        if (mPlaceNeighborhood->FindLotByName(outName) == nullptr) {
            return true;
        }
        outName->Sprintf(kUniqueNameFmt, baseName.Data(), i);
    }
    return false;
}

// 0x6acc2a
void cTSUserToolPlaceLotFromInventory::ComputePlacementRect(int32_t *outRect) const
{
    if (mPreviewLot == nullptr) {
        return;
    }
    const int32_t relRot = (mRotation - static_cast<int32_t>(mBaseLotInfo->GetRotation()) + 4) % 4;
    const bool oddRot = (relRot & 1) != 0;
    const int32_t spanX = oddRot ? mLotDepth : mLotWidth;
    const int32_t spanY = oddRot ? mLotWidth : mLotDepth;
    outRect[0] = mTileX;
    outRect[1] = mTileY;
    outRect[2] = mTileX + spanX;
    outRect[3] = mTileY + spanY;
}

// 0x6ad1e1
bool cTSUserToolPlaceLotFromInventory::PlaceInventoryLot(const cIGZString *lotName)
{
    int32_t rect[4] = {};
    ComputePlacementRect(rect);

    auto *const previewBase = static_cast<cITSBaseLotInfo *>(mPreviewLot->GetBaseLotInfo());
    cRZAutoRefCount<cITSBaseLotInfo> baseLotInfo(previewBase->Clone());
    RemovePreviewLot();

    cRZAutoRefCount<cITSLotInfo> lot;
    cRZAutoRefCount<cITSFamily> family;
    ifaces::cITSLotInfo *rawLot = nullptr;
    const bool ok =
        mLotCatalog->PlaceLot(mPermanentList, !mHasFamily, mCatalogIndex, false, &rawLot, family.AsOut());
    *lot.AsPPVoid() = rawLot;
    if (!ok) {
        return false;
    }

    baseLotInfo->ClearFlags(1u);
    baseLotInfo->SetName(*lotName);
    lot->SetBaseLotInfo(baseLotInfo.Get());
    lot->SetOrigin(rect[0], rect[1]);
    cTSUserToolPlaceLotHelpers::RemoveRemovableOccupants(this, rect);
    AlignLotEdges(rect, false);
    cTSUserToolPlaceLotHelpers::SnapRoadsInRect(this, rect);
    lot->SetRotation(static_cast<uint8_t>(mRotation));

    const uint32_t lotType = baseLotInfo->GetLotType();
    if (lotType == 4u || lotType == 6u || lotType == 7u || lotType == 10u) {
        baseLotInfo->MarkChanged(kFlagDirtyCatalogType);
        cRZAutoRefCount<cIGZMessage2Standard> msg;
        if (auto *const raw = new cRZMessage2Standard()) {
            msg.Assign(As<cIGZMessage2Standard>(raw));
        }
        if (msg.Get() != nullptr) {
            msg->SetType(kMsgCatalogChanged);
            auto *const server = As<cIGZMessageServer2>(GetCachedMessageServer());
            server->MessagePost(msg.Get(), false);
        }
    }

    mPlaceNeighborhood->AddLot(lot.Get());
    const float edgeHeight = cTSUserToolPlaceLotHelpers::GetEdgeHeight(this, mRotation);
    lot->SetElevation(edgeHeight);
    cTSUserToolPlaceLotHelpers::CheckAndApplyLotHeights(this, lot->GetLotNumber(), baseLotInfo.Get(), rect[0], rect[1],
                                                        mRotation, false);
    cTSUserToolPlaceLotHelpers::UpdateLotTerrainType(this, lot.Get());

    if (family.Get() != nullptr) {
        family->SetHomeLot(static_cast<uint32_t>(lot->GetLotNumber()));
        family->SetBusinessLot(static_cast<uint32_t>(lot->GetLotNumber()));
    }
    if (baseLotInfo->HasFlags(kFlagBeachLot)) {
        cTSUserToolPlaceLotHelpers::FlattenBeachEdge(this, rect, mRotation);
    }
    baseLotInfo->MarkChanged(kFlagPlacedLotReady);
    return true;
}

// 0x6ad470
void cTSUserToolPlaceLotFromInventory::RemovePreviewLot()
{
    if (mPreviewLot != nullptr) {
        mPlaceNeighborhood->RemoveLot(mPreviewLot->GetLotNumber());
        reinterpret_cast<RZUnknownSlot *>(&mPreviewLot)->Assign(nullptr);
    }
}

// 0x6ad599
void cTSUserToolPlaceLotFromInventory::UpdatePlacementPreview()
{
    mPlacementValid = static_cast<cITSPlaceNewLot *>(this)->CanPlaceNewLot();
    ClearPreviewScene();

    const int32_t relRot = (mRotation - static_cast<int32_t>(mBaseLotInfo->GetRotation()) + 4) % 4;
    bool edgeFlags[4] = {};
    for (int32_t i = 0; i < 4; ++i) {
        const int32_t edgeIdx = (i + relRot) % 4;
        edgeFlags[edgeIdx] = mBaseLotInfo->HasRoadOnSide(static_cast<uint32_t>(i));
    }

    cGZRect gzRect{};
    ComputePlacementRect(&gzRect.left);
    cTSUserToolPlaceLotHelpers::UpdatePreviewScene(this, &gzRect, mPlacementValid, edgeFlags, true,
                                                   static_cast<uint32_t>(mRotation));
}

// ---- Adapters ---------------------------------------------------------------------------------------------------

cTSUserToolPlaceLotFromInventory *__fastcall cTSUserToolPlaceLotFromInventoryAdapters::Construct(
    cTSUserToolPlaceLotFromInventory *self, void *)
{
    return new (self) cTSUserToolPlaceLotFromInventory();
}

void __fastcall cTSUserToolPlaceLotFromInventoryAdapters::Destruct(cTSUserToolPlaceLotFromInventory *self, void *)
{
    self->cTSUserToolPlaceLotFromInventory::~cTSUserToolPlaceLotFromInventory();
}

cTSUserToolPlaceLotFromInventory *__fastcall cTSUserToolPlaceLotFromInventoryAdapters::DeletingDestructor(
    cTSUserToolPlaceLotFromInventory *self, void *, uint32_t flags)
{
    self->cTSUserToolPlaceLotFromInventory::~cTSUserToolPlaceLotFromInventory();
    if (flags & 1) {
        ::operator delete(self, sizeof(cTSUserToolPlaceLotFromInventory));
    }
    return self;
}

bool __fastcall cTSUserToolPlaceLotFromInventoryAdapters::Init(cTSUserToolPlaceLotFromInventory *self, void *,
                                                               uint32_t a1)
{
    return self->cTSUserToolPlaceLotFromInventory::Init(a1);
}

bool __fastcall cTSUserToolPlaceLotFromInventoryAdapters::Shutdown(cTSUserToolPlaceLotFromInventory *self, void *)
{
    return self->cTSUserToolPlaceLotFromInventory::Shutdown();
}

uint32_t __fastcall cTSUserToolPlaceLotFromInventoryAdapters::UnidentifiedSlot10(
    cTSUserToolPlaceLotFromInventory *self, void *, uint32_t a1, uint32_t a2)
{
    return self->cTSUserToolPlaceLotFromInventory::UnidentifiedSlot10(a1, a2);
}

void __fastcall cTSUserToolPlaceLotFromInventoryAdapters::UnidentifiedSlot13(cTSUserToolPlaceLotFromInventory *self,
                                                                             void *)
{
    self->cTSUserToolPlaceLotFromInventory::UnidentifiedSlot13();
}

uint32_t __fastcall cTSUserToolPlaceLotFromInventoryAdapters::UnidentifiedSlot15(
    cTSUserToolPlaceLotFromInventory *self, void *)
{
    return self->cTSUserToolPlaceLotFromInventory::UnidentifiedSlot15();
}

void __fastcall cTSUserToolPlaceLotFromInventoryAdapters::OnLeftDown(cTSUserToolPlaceLotFromInventory *self, void *,
                                                                     const float *worldXY)
{
    self->cTSUserToolPlaceLotFromInventory::OnLeftDown(worldXY);
}

void __fastcall cTSUserToolPlaceLotFromInventoryAdapters::OnLeftUp(cTSUserToolPlaceLotFromInventory *self, void *,
                                                                   const float *worldXY)
{
    self->cTSUserToolPlaceLotFromInventory::OnLeftUp(worldXY);
}

void __fastcall cTSUserToolPlaceLotFromInventoryAdapters::OnHoverMove(cTSUserToolPlaceLotFromInventory *self, void *,
                                                                      const float *worldXY)
{
    self->cTSUserToolPlaceLotFromInventory::OnHoverMove(worldXY);
}

void __fastcall cTSUserToolPlaceLotFromInventoryAdapters::OnDragMove(cTSUserToolPlaceLotFromInventory *self, void *,
                                                                     const float *worldXY)
{
    self->cTSUserToolPlaceLotFromInventory::OnDragMove(worldXY);
}

void __fastcall cTSUserToolPlaceLotFromInventoryAdapters::SetLotOrigin(cITSPlaceNewLot *face, void *, int32_t tileX,
                                                                       int32_t tileY)
{
    static_cast<cTSUserToolPlaceLotFromInventory *>(face)->cTSUserToolPlaceLotFromInventory::SetLotOrigin(tileX,
                                                                                                           tileY);
}

void __fastcall cTSUserToolPlaceLotFromInventoryAdapters::SetLotRotation(cTSUserToolPlaceLotFromInventory *self,
                                                                         void *, int32_t rotation)
{
    self->cTSUserToolPlaceLotFromInventory::SetLotRotation(rotation);
}

bool __fastcall cTSUserToolPlaceLotFromInventoryAdapters::CanPlaceNewLot(cITSPlaceNewLot *face, void *)
{
    return static_cast<cTSUserToolPlaceLotFromInventory *>(face)->cTSUserToolPlaceLotFromInventory::CanPlaceNewLot();
}

bool __fastcall cTSUserToolPlaceLotFromInventoryAdapters::PlaceNewLot(cITSPlaceNewLot *face, void *,
                                                                      const cIGZString *name, uint32_t lotType)
{
    return static_cast<cTSUserToolPlaceLotFromInventory *>(face)->cTSUserToolPlaceLotFromInventory::PlaceNewLot(
        name, lotType);
}

void __fastcall cTSUserToolPlaceLotFromInventoryAdapters::CreatePreviewLot(cTSUserToolPlaceLotFromInventory *self,
                                                                           void *)
{
    self->cTSUserToolPlaceLotFromInventory::CreatePreviewLot();
}

bool __fastcall cTSUserToolPlaceLotFromInventoryAdapters::GenerateUniqueLotName(cTSUserToolPlaceLotFromInventory *self,
                                                                                void *, cRZString *outName)
{
    return self->cTSUserToolPlaceLotFromInventory::GenerateUniqueLotName(outName);
}

void __fastcall cTSUserToolPlaceLotFromInventoryAdapters::ComputePlacementRect(cTSUserToolPlaceLotFromInventory *self,
                                                                               void *, int32_t *outRect)
{
    self->cTSUserToolPlaceLotFromInventory::ComputePlacementRect(outRect);
}

bool __fastcall cTSUserToolPlaceLotFromInventoryAdapters::PlaceInventoryLot(cTSUserToolPlaceLotFromInventory *self,
                                                                            void *, const cIGZString *lotName)
{
    return self->cTSUserToolPlaceLotFromInventory::PlaceInventoryLot(lotName);
}

void __fastcall cTSUserToolPlaceLotFromInventoryAdapters::RemovePreviewLot(cTSUserToolPlaceLotFromInventory *self,
                                                                           void *)
{
    self->cTSUserToolPlaceLotFromInventory::RemovePreviewLot();
}

void __fastcall cTSUserToolPlaceLotFromInventoryAdapters::UpdatePlacementPreview(
    cTSUserToolPlaceLotFromInventory *self, void *)
{
    self->cTSUserToolPlaceLotFromInventory::UpdatePlacementPreview();
}
