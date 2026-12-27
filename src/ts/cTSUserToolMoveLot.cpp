#include "ts/cTSUserToolMoveLot.h"

#include "game/vtable.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZMessage2Standard.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighborhood.h"
#include "ui/cTSWinSceneGraph.h"

#include <new>

namespace {

constexpr uint32_t kMsgCancelToolTrigger = 0x8ca297e2u;
constexpr uint32_t kMsgRotateLot = 0xacb3a629u;
constexpr uint32_t kMsgLotBeforeMove = 0xb1u;
constexpr uint32_t kFlagBeachLot = 0x80u;
constexpr uint32_t kFlagLotMoving = 0x100u;
constexpr uint32_t kLotTypeApartmentBase = 8u;

constexpr uint32_t kCursorDefault = 0u;
constexpr uint32_t kCursorBusy = 1u;
constexpr uint32_t kCursorHoverLot = 0x19u;
constexpr uint32_t kCursorGrabLot = 0x1au;
constexpr uint32_t kRotationDragCursors[4] = {0x1cu, 0x1eu, 0x1fu, 0x1du};

// Minimal view for cTSLotInfo slot 26 (0x4c9cc0: HasLotResources) returning bool.
class cILotMovableView : public vtable_detail::Pad<26> {
public:
    virtual bool HasLotResources() = 0; // slot 26 (+0x68)
};

} // namespace

// 0x6ad636
cTSUserToolMoveLot::cTSUserToolMoveLot()
    : mMoveInitialized(false),
      mMovingLot(false),
      mRotatingLot(false),
      mHoverLotMovable(false),
      mPlacementValid(false),
      mHoveredLotName(),
      mSelectedLot(nullptr)
{
    mShowCursor = false;
}

// 0x6ad685
cTSUserToolMoveLot::~cTSUserToolMoveLot()
{
    cTSUserToolMoveLot::Shutdown();
    if (mSelectedLot != nullptr) {
        mSelectedLot->Release();
    }
}

// 0x6adc40
cTSUserToolMoveLot *__cdecl cTSUserToolMoveLot::Create()
{
    return new cTSUserToolMoveLot();
}

// 0x6adcfd
bool cTSUserToolMoveLot::Init(uint32_t a1)
{
    cTSUserToolPlaceLotBase::Init(a1);
    mMoveInitialized = true;
    return true;
}

// 0x6adff4
bool cTSUserToolMoveLot::Shutdown()
{
    if (mMoveInitialized) {
        ClearPreviewScene();
        SetLotToolDisabled(false);
        mMoveInitialized = false;
        mHoverLotMovable = false;
        mPlacementValid = false;
        if (mMovingLot) {
            PostCurrentLotState();
            mMovingLot = false;
        }
        reinterpret_cast<RZUnknownSlot *>(&mSelectedLot)->Assign(nullptr);
        cTSUserToolPlaceLotBase::Shutdown();
    }
    return true;
}

// 0x6ade02
uint32_t cTSUserToolMoveLot::UnidentifiedSlot10(uint32_t a1, uint32_t a2)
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
        PostCurrentLotState();
        ClearPreviewScene();
        SetLotToolDisabled(false);
        reinterpret_cast<RZUnknownSlot *>(&mSelectedLot)->Assign(nullptr);
        mMovingLot = false;
        mRotatingLot = false;
        mHoverLotMovable = false;
        cTSUserToolPlaceLotHelpers::CancelTool(this);
        return 1;
    }
    if (msgType == kMsgRotateLot) {
        const int32_t delta = static_cast<int32_t>(msg->GetData1());
        const int32_t step = (delta > 0) ? 1 : 3;
        mTargetRotation = (mTargetRotation + step) % 4;
        cTSUserToolPlaceLotHelpers::PostMoveLotMessage(static_cast<uint32_t>(mLotId),
                                                         static_cast<uint32_t>(mTargetRotation), false);
        RefreshPreview();
        return 1;
    }
    return 0;
}

// 0x6adc75
uint32_t cTSUserToolMoveLot::UnidentifiedSlot15()
{
    return kClassId;
}

// 0x6adec8
uint32_t cTSUserToolMoveLot::OnMouseEventInternal(uint32_t, uint32_t eventType, const int32_t *pos)
{
    switch (eventType) {
    case 3:
        OnMouseMove(pos);
        return 1;
    case 4:
        OnLeftDown(pos);
        return 1;
    case 5:
        OnLeftUp(pos);
        return 1;
    default:
        return 0;
    }
}

// 0x6ad700
void cTSUserToolMoveLot::OnLeftDown(const int32_t *pos)
{
    if (!mMovingLot) {
        if (mHoverLotMovable) {
            mSceneGraphWin->SetCursor(kCursorGrabLot);
        }
        return;
    }
    float worldXY[2] = {};
    if (PickGround(pos[0], pos[1], worldXY)) {
        mRotatingLot = true;
        mRotateStartWorldXY[0] = worldXY[0];
        mRotateStartWorldXY[1] = worldXY[1];
    }
}

// 0x6ad759
void cTSUserToolMoveLot::OnMouseMove(const int32_t *pos)
{
    if (mSceneGraphWin == nullptr) {
        return;
    }
    if (!mMovingLot) {
        if (!PickLotWithName(pos, &mLotId, &mHoveredLotName) || !IsLotMovable(mLotId)) {
            mSceneGraphWin->SetCursor(kCursorDefault);
            mHoverLotMovable = false;
            return;
        }
        mSceneGraphWin->SetCursor(kCursorHoverLot);
        mHoverLotMovable = true;
        auto *const lot = static_cast<cITSLotInfo *>(mPlaceNeighborhood->GetLot(mLotId));
        reinterpret_cast<RZUnknownSlot *>(&mSelectedLot)->Assign(lot);
        mTargetRotation = static_cast<int32_t>(mSelectedLot->GetRotation());
        mSelectedLot->GetOrigin(&mTargetOrigin[0], &mTargetOrigin[1]);
        mPlacementValid = true;
        return;
    }
    if (!mRotatingLot) {
        float worldXY[2] = {};
        if (PickGround(pos[0], pos[1], worldXY)) {
            WorldToTile(worldXY, &mTargetOrigin[0], &mTargetOrigin[1]);
            cTSUserToolPlaceLotHelpers::PostLotPlacementMessage(static_cast<uint32_t>(mLotId), mTargetOrigin, false);
            RefreshPreview();
        }
        return;
    }
    UpdateRotationDrag(pos);
}

// 0x6ad86a
void cTSUserToolMoveLot::OnLeftUp(const int32_t *)
{
    if (mSelectedLot == nullptr) {
        return;
    }
    // Original calls cTSUserToolBase::SetCursor(1) (0x78d916), which guards mSceneGraphWin at +0x04 and calls slot 17.
    if (mSceneGraphWin != nullptr) {
        mSceneGraphWin->SetCursor(kCursorBusy);
    }
    if (!mMovingLot) {
        if (mHoverLotMovable) {
            mMovingLot = true;
            SetLotToolDisabled(true);
        }
        return;
    }

    int32_t rect[4] = {};
    ComputeTargetRect(rect);
    mRotatingLot = false;
    mPlacementValid = CanPlaceRotatedLot(rect);
    if (!mPlacementValid) {
        return;
    }

    mSceneGraphWin->SetCursor(kCursorDefault);
    SetLotToolDisabled(false);

    auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
    cRZAutoRefCount<cIGZMessage2Standard> msg;
    if (auto *const raw = new cRZMessage2Standard()) {
        msg.Assign(static_cast<cIGZMessage2Standard *>(raw));
    }
    msg->SetType(kMsgLotBeforeMove);
    msg->SetData1(static_cast<uint32_t>(mSelectedLot->GetLotNumber()));
    server->MessageSend(msg.Get());

    mMovingLot = false;
    ClearPreviewScene();
    cTSUserToolPlaceLotHelpers::RemoveRemovableOccupants(this, rect);

    auto *const baseLotInfo = static_cast<cITSBaseLotInfo *>(mSelectedLot->GetBaseLotInfo());
    AlignLotEdges(rect, false);
    cTSUserToolPlaceLotHelpers::SnapRoadsInRect(this, rect);

    mSelectedLot->SetOrigin(mTargetOrigin[0], mTargetOrigin[1]);
    mSelectedLot->SetRotation(static_cast<uint8_t>(mTargetRotation));
    const float edgeHeight = cTSUserToolPlaceLotHelpers::GetEdgeHeight(this, mTargetRotation);
    mSelectedLot->SetElevation(edgeHeight);

    cTSUserToolPlaceLotHelpers::CheckAndApplyLotHeights(this, mSelectedLot->GetLotNumber(), baseLotInfo,
                                                        mTargetOrigin[0], mTargetOrigin[1], mTargetRotation, false);
    if (baseLotInfo->HasFlags(kFlagBeachLot)) {
        cTSUserToolPlaceLotHelpers::FlattenBeachEdge(this, rect, mTargetRotation);
    }

    baseLotInfo->MarkChanged(kFlagLotMoving);
    cTSUserToolPlaceLotHelpers::PostLotPlacementMessage(static_cast<uint32_t>(mLotId), mTargetOrigin, true);
    cTSUserToolPlaceLotHelpers::UpdateLotTerrainType(this, mSelectedLot);
    baseLotInfo->ClearFlags(1);

    if (baseLotInfo->GetLotType() == kLotTypeApartmentBase) {
        const int32_t connCount = mSelectedLot->GetConnectionCount();
        for (int32_t i = 0; i < connCount; ++i) {
            const int32_t connLotId = mSelectedLot->GetConnectionUnidentified0(i);
            auto *const connLot = static_cast<cITSLotInfo *>(TSGlobals()->GetNeighborhood()->GetLot(connLotId));
            if (connLot == nullptr) {
                continue;
            }
            connLot->SetOrigin(mTargetOrigin[0], mTargetOrigin[1]);
            connLot->SetRotation(static_cast<uint8_t>(mTargetRotation));
            connLot->SetElevation(edgeHeight);
            auto *const connBase = static_cast<cITSBaseLotInfo *>(connLot->GetBaseLotInfo());
            connBase->MarkChanged(kFlagLotMoving);
            cTSUserToolPlaceLotHelpers::PostLotPlacementMessage(static_cast<uint32_t>(connLotId), mTargetOrigin, true);
            cTSUserToolPlaceLotHelpers::UpdateLotTerrainType(this, connLot);
            auto *const connBaseAfter = static_cast<cITSBaseLotInfo *>(connLot->GetBaseLotInfo());
            connBaseAfter->ClearFlags(1);
        }
    }

    reinterpret_cast<RZUnknownSlot *>(&mSelectedLot)->Assign(nullptr);
    mMovingLot = false;
    mRotatingLot = false;
    mHoverLotMovable = false;
    cTSUserToolPlaceLotHelpers::CancelTool(this);
}

// 0x6adb89
void cTSUserToolMoveLot::RefreshPreview()
{
    if (mSelectedLot == nullptr) {
        return;
    }
    int32_t rect[4] = {};
    ComputeTargetRect(rect);
    mPlacementValid = CanPlaceRotatedLot(rect);
    ClearPreviewScene();

    auto *const baseLotInfo = static_cast<cITSBaseLotInfo *>(mSelectedLot->GetBaseLotInfo());
    if (baseLotInfo == nullptr) {
        return;
    }
    const int32_t deltaRot = ((mTargetRotation - static_cast<int32_t>(baseLotInfo->GetRotation())) + 4) % 4;
    bool edgeFlags[4] = {};
    for (int i = 0; i < 4; ++i) {
        edgeFlags[(i + deltaRot) % 4] = baseLotInfo->HasRoadOnSide(static_cast<uint32_t>(i));
    }
    const cGZRect gzRect{rect[0], rect[1], rect[2], rect[3]};
    cTSUserToolPlaceLotHelpers::UpdatePreviewScene(this, &gzRect, mPlacementValid, edgeFlags, true,
                                                   static_cast<uint32_t>(mTargetRotation));
}

// 0x6adc7b
void cTSUserToolMoveLot::ComputeTargetRect(int32_t *outRect) const
{
    if (mSelectedLot == nullptr) {
        return;
    }
    auto *const baseLotInfo = static_cast<cITSBaseLotInfo *>(mSelectedLot->GetBaseLotInfo());
    const int32_t baseRot = static_cast<int32_t>(baseLotInfo->GetRotation());
    int32_t width = 0;
    int32_t depth = 0;
    baseLotInfo->GetSize(&width, &depth);
    if ((((mTargetRotation - baseRot) + 4) & 1) != 0) {
        const int32_t tmp = width;
        width = depth;
        depth = tmp;
    }
    outRect[0] = mTargetOrigin[0];
    outRect[1] = mTargetOrigin[1];
    outRect[2] = mTargetOrigin[0] + width;
    outRect[3] = mTargetOrigin[1] + depth;
}

// 0x6add16
bool cTSUserToolMoveLot::CanPlaceRotatedLot(const int32_t *rect)
{
    if (mSelectedLot == nullptr) {
        return false;
    }
    auto *const baseLotInfo = static_cast<cITSBaseLotInfo *>(mSelectedLot->GetBaseLotInfo());
    const bool allowWater = baseLotInfo->HasFlags(kFlagBeachLot);
    if (!cTSUserToolPlaceLotHelpers::CanPlaceLot(this, rect, mSelectedLot, allowWater)) {
        return false;
    }
    auto *const baseAfter = static_cast<cITSBaseLotInfo *>(mSelectedLot->GetBaseLotInfo());
    const int32_t deltaRot = ((mTargetRotation - static_cast<int32_t>(baseAfter->GetRotation())) + 4) % 4;
    for (int i = 0; i < 4; ++i) {
        if (baseAfter->HasRoadOnSide(static_cast<uint32_t>(i)) != mEdgeEnabled[(i + deltaRot) % 4]) {
            return false;
        }
    }
    return cTSUserToolPlaceLotHelpers::CheckAndApplyLotHeights(this, mSelectedLot->GetLotNumber(), baseAfter,
                                                               mTargetOrigin[0], mTargetOrigin[1], mTargetRotation,
                                                               true);
}

// 0x6adddd
bool cTSUserToolMoveLot::IsLotMovable(int32_t lotId) const
{
    if (mPlaceNeighborhood == nullptr) {
        return false;
    }
    auto *const lot = static_cast<cITSLotInfo *>(mPlaceNeighborhood->GetLot(lotId));
    if (lot == nullptr) {
        return false;
    }
    return As<cILotMovableView>(lot)->HasLotResources();
}

// 0x6adf03
void cTSUserToolMoveLot::PostCurrentLotState() const
{
    if (mSelectedLot == nullptr) {
        return;
    }
    const uint32_t rotation = mSelectedLot->GetRotation();
    int32_t origin[2] = {};
    mSelectedLot->GetOrigin(&origin[0], &origin[1]);
    cTSUserToolPlaceLotHelpers::PostMoveLotMessage(static_cast<uint32_t>(mLotId), rotation, true);
    cTSUserToolPlaceLotHelpers::PostLotPlacementMessage(static_cast<uint32_t>(mLotId), origin, true);
}

// 0x6adf57
void cTSUserToolMoveLot::UpdateRotationDrag(const int32_t *pos)
{
    float worldXY[2] = {};
    if (!PickGround(pos[0], pos[1], worldXY)) {
        return;
    }
    uint32_t orientation = 0;
    if (!cTSUserToolPlaceLotHelpers::ComputeDragOrientation(mRotateStartWorldXY, worldXY, &orientation)) {
        return;
    }
    cTSUserToolPlaceLotHelpers::SetRotationCursor(this, orientation);
    if (static_cast<int32_t>(orientation) == mTargetRotation) {
        return;
    }
    mTargetRotation = static_cast<int32_t>(orientation);
    RefreshPreview();
    if (orientation < 4) {
        mSceneGraphWin->SetCursor(kRotationDragCursors[orientation]);
    }
    cTSUserToolPlaceLotHelpers::PostMoveLotMessage(static_cast<uint32_t>(mLotId), orientation, false);
}

// ---- Adapters ---------------------------------------------------------------------------------------------------

cTSUserToolMoveLot *__fastcall cTSUserToolMoveLotAdapters::Construct(cTSUserToolMoveLot *self, void *)
{
    return new (self) cTSUserToolMoveLot();
}

void __fastcall cTSUserToolMoveLotAdapters::Destruct(cTSUserToolMoveLot *self, void *)
{
    self->cTSUserToolMoveLot::~cTSUserToolMoveLot();
}

cTSUserToolMoveLot *__fastcall cTSUserToolMoveLotAdapters::DeletingDestructor(cTSUserToolMoveLot *self, void *,
                                                                              uint32_t flags)
{
    self->cTSUserToolMoveLot::~cTSUserToolMoveLot();
    if (flags & 1) ::operator delete(self, sizeof(cTSUserToolMoveLot));
    return self;
}

bool __fastcall cTSUserToolMoveLotAdapters::Init(cTSUserToolMoveLot *self, void *, uint32_t a1)
{
    return self->cTSUserToolMoveLot::Init(a1);
}

bool __fastcall cTSUserToolMoveLotAdapters::Shutdown(cTSUserToolMoveLot *self, void *)
{
    return self->cTSUserToolMoveLot::Shutdown();
}

uint32_t __fastcall cTSUserToolMoveLotAdapters::UnidentifiedSlot10(cTSUserToolMoveLot *self, void *, uint32_t a1,
                                                                   uint32_t a2)
{
    return self->cTSUserToolMoveLot::UnidentifiedSlot10(a1, a2);
}

uint32_t __fastcall cTSUserToolMoveLotAdapters::UnidentifiedSlot15(cTSUserToolMoveLot *self, void *)
{
    return self->cTSUserToolMoveLot::UnidentifiedSlot15();
}

uint32_t __fastcall cTSUserToolMoveLotAdapters::OnMouseEventInternal(cTSUserToolMoveLot *self, void *, uint32_t flags,
                                                                     uint32_t eventType, const int32_t *pos)
{
    return self->cTSUserToolMoveLot::OnMouseEventInternal(flags, eventType, pos);
}

void __fastcall cTSUserToolMoveLotAdapters::OnLeftDown(cTSUserToolMoveLot *self, void *, const int32_t *pos)
{
    self->cTSUserToolMoveLot::OnLeftDown(pos);
}

void __fastcall cTSUserToolMoveLotAdapters::OnMouseMove(cTSUserToolMoveLot *self, void *, const int32_t *pos)
{
    self->cTSUserToolMoveLot::OnMouseMove(pos);
}

void __fastcall cTSUserToolMoveLotAdapters::OnLeftUp(cTSUserToolMoveLot *self, void *, const int32_t *pos)
{
    self->cTSUserToolMoveLot::OnLeftUp(pos);
}

void __fastcall cTSUserToolMoveLotAdapters::RefreshPreview(cTSUserToolMoveLot *self, void *)
{
    self->cTSUserToolMoveLot::RefreshPreview();
}

void __fastcall cTSUserToolMoveLotAdapters::ComputeTargetRect(cTSUserToolMoveLot *self, void *, int32_t *outRect)
{
    self->cTSUserToolMoveLot::ComputeTargetRect(outRect);
}

bool __fastcall cTSUserToolMoveLotAdapters::CanPlaceRotatedLot(cTSUserToolMoveLot *self, void *, const int32_t *rect)
{
    return self->cTSUserToolMoveLot::CanPlaceRotatedLot(rect);
}

bool __fastcall cTSUserToolMoveLotAdapters::IsLotMovable(cTSUserToolMoveLot *self, void *, int32_t lotId)
{
    return self->cTSUserToolMoveLot::IsLotMovable(lotId);
}

void __fastcall cTSUserToolMoveLotAdapters::PostCurrentLotState(cTSUserToolMoveLot *self, void *)
{
    self->cTSUserToolMoveLot::PostCurrentLotState();
}

void __fastcall cTSUserToolMoveLotAdapters::UpdateRotationDrag(cTSUserToolMoveLot *self, void *, const int32_t *pos)
{
    self->cTSUserToolMoveLot::UpdateRotationDrag(pos);
}
