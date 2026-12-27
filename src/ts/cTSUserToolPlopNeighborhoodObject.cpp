#include "ts/cTSUserToolPlopNeighborhoodObject.h"

#include "game/vtable.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNHoodOccupant.h"
#include "ts/cTSNHoodOccupantManager.h"
#include "ts/cTSNHoodTerrain.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSString.h"
#include "ts/cTSUserToolUndoManager.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSWinSceneGraph.h"

#include <cmath>
#include <cstring>
#include <new>
#include <utility>

namespace {

constexpr uint32_t kMsgLotDragState = 0xdfu;
constexpr uint32_t kMsgCancelToolTrigger = 0x8ca297e2u;
constexpr uint32_t kMsgRotateObject = 0xacb3a629u;
constexpr uint32_t kMsgDeleteObject = 0xecb3fb43u;
constexpr uint32_t kMsgOccupantChanged = 0x4c095286u;
constexpr uint32_t kMsgOccupantHighlight = 0x4d501e65u;
constexpr uint32_t kMsgOccupantUnhighlight = 0x6d501e6eu;
constexpr uint32_t kHighlightInvalidColor = 0xffff0000u;

constexpr uint32_t kCursorDefault = 1u;
constexpr uint32_t kCursorHover = 0x19u;
constexpr uint32_t kCursorGrab = 0x1au;

constexpr uint32_t kStringGroupUI = 0x7f3a262au;
constexpr uint16_t kStrTablePlacementError = 0x89u;
constexpr uint32_t kTooltipDurationMs = 3000u;

constexpr uint32_t kErrLotOverlap = 1u;
constexpr uint32_t kErrOccupantOverlap = 2u;
constexpr uint32_t kErrNeedsLand = 3u;
constexpr uint32_t kErrNeedsWater = 4u;

constexpr uint32_t kPlacementTypeLand = 0u;
constexpr uint32_t kPlacementTypeWater = 1u;
constexpr uint8_t kOccupantTypeFlora = 1u;
constexpr uint8_t kOccupantTypeProp = 8u;
constexpr uint8_t kOccupantRoadMask = 6u;
constexpr uint32_t kLayerFlora = 0u;
constexpr uint32_t kLayerProp = 3u;
constexpr uint8_t kFindOccupantsMask = 2u;

constexpr uint32_t kCtorRandomSeedSite = 0x6b18c1u;
constexpr float kTileSize = 10.0f;
constexpr float kRotateStepDeg = 10.0f;
constexpr float kFullCircleDeg = 360.0f;
constexpr float kHalfCircleDeg = 180.0f;
constexpr float kPiFloat = 3.1415927410125732421875f; // 0x40490fdb
constexpr float kDragRotateThreshold = 16.0f;
constexpr int32_t kMaxFloatUlpNeg = -32;
constexpr int32_t kMaxFloatUlpPos = 31;

// Local typed view for the user-tool config/proxy object passed to Init (slot 78, +0x138).
class cIPlopToolConfigView : public vtable_detail::Pad<78> {
public:
    virtual const uint32_t *GetObjectGuidPtr() = 0; // slot 78 (+0x138)
};

// Local typed view for cITSProductNeighborhoodObject slots 7, 9, 10, 11, 12 used by placement logic.
class cIProductNHoodPlacementView : public vtable_detail::Pad<7> {
public:
    virtual uint32_t GetProductKind() = 0;   // slot 7 (+0x1c): 0=flora, 1..4=prop
    virtual void UnidentifiedSlot8() = 0;    // slot 8 (+0x20)
    virtual bool GetAllowLotOverlap() = 0;   // slot 9 (+0x24)
    virtual bool GetForceLotCheck() = 0;     // slot 10 (+0x28)
    virtual bool GetAllowOccOverlap() = 0;   // slot 11 (+0x2c)
    virtual uint32_t GetPlacementType() = 0; // slot 12 (+0x30): 0=land, 1=water
};

// Local typed view for cIGZSndSys UI sound playback (slot 11, +0x2c).
class cISoundPlayUiView : public vtable_detail::Pad<11> {
public:
    virtual void PlayUiSound(uint32_t channel, uint32_t soundKey, uint32_t a, uint32_t b,
                             uint32_t c) = 0; // slot 11 (+0x2c)
};

struct UnknownReleaseGuard {
    cIGZUnknown *mObj;
    ~UnknownReleaseGuard() noexcept
    {
        if (mObj != nullptr) {
            mObj->Release();
        }
    }
};

struct ServiceRefVectorGuard {
    ServiceRefVector &mVec;
    ~ServiceRefVectorGuard() noexcept { mVec.ReleaseAndFree(); }
};

template <class T> void AssignSlot(T *&slot, T *next)
{
    if (slot == next) {
        return;
    }
    if (next != nullptr) {
        next->AddRef();
    }
    T *const old = slot;
    slot = next;
    if (old != nullptr) {
        old->Release();
    }
}

void PlaySoundKey(uint32_t key)
{
    if (GetCachedSoundProbe() != nullptr) {
        As<cISoundPlayUiView>(GetCachedSoundProbe())->PlayUiSound(1u, key, 0, 0, 0);
    }
}

void QueryOccupantRotation(cITSNHoodOccupant *occupant, float *outRotation)
{
    cRZAutoRefCount<cITSNHoodPropOccupant> prop;
    cRZAutoRefCount<cITSNHoodFloraOccupant> flora;
    if (occupant->QueryInterface(cITSNHoodPropOccupant::kIid, prop.AsPPVoid())) {
        *outRotation = prop->GetRotation();
    } else if (occupant->QueryInterface(cITSNHoodFloraOccupant::kIid, flora.AsPPVoid())) {
        *outRotation = flora->GetRotation();
    }
}

// Gives a new flora or prop occupant its product and rotation.
template <class Occupant>
cITSNHoodOccupant *SetUp(Occupant *occupant, const ProductRef &product, float rotation)
{
    occupant->SetProduct(reinterpret_cast<cITSProductNeighborhoodObject *>(product.Get()));
    occupant->SetRotation(rotation);
    return occupant->AsOccupant();
}

// Turns the occupant; false for one that has no rotation.
bool SetOccupantRotation(cITSNHoodOccupant *occupant, float rotation)
{
    cRZAutoRefCount<cITSNHoodPropOccupant> prop;
    cRZAutoRefCount<cITSNHoodFloraOccupant> flora;
    if (occupant->QueryInterface(cITSNHoodPropOccupant::kIid, prop.AsPPVoid())) {
        prop->SetRotation(rotation);
        return true;
    }
    if (occupant->QueryInterface(cITSNHoodFloraOccupant::kIid, flora.AsPPVoid())) {
        flora->SetRotation(rotation);
        return true;
    }
    return false;
}

// Converts IEEE-754 float bits to a sign-magnitude-ordered integer matching 0x6b2826's ULP distance check.
uint32_t FloatToOrdered(float f)
{
    uint32_t bits = 0;
    std::memcpy(&bits, &f, sizeof(bits));
    const uint32_t sign = bits >> 31;
    const uint32_t mask = (0u - sign) >> 1;
    return (bits ^ mask) + sign;
}

bool FloatDiffersUlps(float a, float b)
{
    const int32_t diff = static_cast<int32_t>(FloatToOrdered(a) - FloatToOrdered(b));
    return diff < kMaxFloatUlpNeg || diff > kMaxFloatUlpPos;
}

void PostOccupantMessage(uint32_t type, bool hasData1, uint32_t data1, cITSNHoodOccupant *occupant)
{
    auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
    cRZAutoRefCount<cIGZMessage2Standard> msg;
    if (auto *const raw = new cRZMessage2Standard()) {
        msg.Assign(static_cast<cIGZMessage2Standard *>(raw));
    }
    if (msg) {
        msg->SetType(type);
        if (hasData1) {
            msg->SetData1(data1);
        }
        msg->SetIGZUnknown(occupant);
        server->MessagePost(msg.Get(), false);
    }
}

} // namespace

// ---- cTSUserToolUndoableNHoodObject (0xdec5cc, 0x84 bytes) -------------------------------------------------------

// 0x6bfe4d
cTSUserToolUndoableNHoodObject::cTSUserToolUndoableNHoodObject()
    : mOccupantManager(static_cast<cITSNHoodOccupantManager *>(TSGlobals()->GetOccupantManager()))
{
}

// 0x6bff11
cTSUserToolUndoableNHoodObject::Change::~Change() = default;

// 0x6bfeb5
cTSUserToolUndoableNHoodObject::~cTSUserToolUndoableNHoodObject() noexcept = default;

// 0x6bff98
cIGZUnknown *__cdecl cTSUserToolUndoableNHoodObject::Create()
{
    return static_cast<cITSUserToolUndoable *>(new cTSUserToolUndoableNHoodObject());
}

// 0x6c02ec
uint32_t cTSUserToolUndoableNHoodObject::UndoSelf()
{
    ReverseChange();
    return 0;
}

// 0x6c02ec
uint32_t cTSUserToolUndoableNHoodObject::RedoSelf()
{
    ReverseChange();
    return 0;
}

// 0x6c02f4
uint32_t cTSUserToolUndoableNHoodObject::CommitSelf()
{
    ReverseChange();
    mChange.mActionKind = kActionNone;
    return 0;
}

// 0x6bff78
void cTSUserToolUndoableNHoodObject::CancelMove(cITSNHoodOccupant *)
{
    if (mChange.mActionKind == kActionMoveStart && mChange.mOccupant) {
        mChange.mActionKind = kActionDelete;
        mChange.mOccupant = nullptr;
    }
}

// 0x6bffd3
void cTSUserToolUndoableNHoodObject::RecordPlace(cITSNHoodOccupant *occupant)
{
    mChange.mActionKind = kActionPlace;
    mChange.mOccupant = occupant;
    mChange.mProduct.Assign(occupant->GetCatalogResource());
    occupant->GetPosition(mChange.mStartPos);
    QueryOccupantRotation(occupant, &mChange.mStartRotation);
}

// 0x6c0099
void cTSUserToolUndoableNHoodObject::RecordMoveStart(cITSNHoodOccupant *occupant)
{
    mChange.mActionKind = kActionMoveStart;
    mChange.mOccupant = occupant;
    mChange.mProduct.Assign(occupant->GetCatalogResource());
    occupant->GetPosition(mChange.mStartPos);
    QueryOccupantRotation(occupant, &mChange.mStartRotation);
}

// 0x6c015f
void cTSUserToolUndoableNHoodObject::RecordMoveEnd(cITSNHoodOccupant *occupant)
{
    mChange.mActionKind = kActionMoveEnd;
    mChange.mOccupant = occupant;
    mChange.mProduct.Assign(occupant->GetCatalogResource());
    occupant->GetPosition(mChange.mEndPos);
    QueryOccupantRotation(occupant, &mChange.mEndRotation);
}

// 0x6c0225
void cTSUserToolUndoableNHoodObject::RecordDelete(cITSNHoodOccupant *occupant)
{
    mChange.mActionKind = kActionDelete;
    mChange.mOccupant = nullptr;
    mChange.mProduct.Assign(occupant->GetCatalogResource());
    occupant->GetPosition(mChange.mStartPos);
    QueryOccupantRotation(occupant, &mChange.mStartRotation);
}

// 0x6c0304
void cTSUserToolUndoableNHoodObject::ReverseChange()
{
    if (mChange.mProduct.Get() == nullptr) {
        return;
    }
    bool changed = false;
    switch (mChange.mActionKind) {
    case kActionPlace: changed = TakeAway(mChange); break;
    case kActionDelete: changed = PutBack(mChange); break;
    case kActionMoveEnd: changed = MoveBack(mChange); break;
    default: break;
    }
    if (changed && mChange.mOccupant) {
        PostOccupantMessage(kMsgOccupantChanged, false, 0u, mChange.mOccupant.Get());
    }
}

// 0x6c03d6
bool cTSUserToolUndoableNHoodObject::TakeAway(Change &change)
{
    if (!change.mOccupant) {
        return false;
    }
    mOccupantManager->RemoveOccupant(change.mOccupant.Get());
    change.mOccupant = nullptr;
    change.mActionKind = kActionDelete;
    return true;
}

// 0x6c051c
bool cTSUserToolUndoableNHoodObject::PutBack(Change &change)
{
    if (mOccupantManager->GetOccupantLayerMask(change.mProduct.Get()) == 0) {
        const cRZAutoRefCount<cITSNHoodFloraOccupant> flora(
            static_cast<cITSNHoodFloraOccupant *>(mOccupantManager->CreateFloraOccupant()));
        change.mOccupant = SetUp(flora.Get(), change.mProduct, change.mStartRotation);
    } else {
        const cRZAutoRefCount<cITSNHoodPropOccupant> prop(
            static_cast<cITSNHoodPropOccupant *>(mOccupantManager->CreatePropOccupant()));
        change.mOccupant = SetUp(prop.Get(), change.mProduct, change.mStartRotation);
    }
    change.mOccupant->SetPosition(change.mStartPos);
    mOccupantManager->AddOccupant(change.mOccupant.Get());
    change.mActionKind = kActionPlace;
    return true;
}

// 0x6c0410
bool cTSUserToolUndoableNHoodObject::MoveBack(Change &change)
{
    if (!change.mOccupant) {
        return false;
    }
    change.mOccupant->SetPosition(change.mStartPos);
    std::swap(change.mStartPos, change.mEndPos);
    if (SetOccupantRotation(change.mOccupant.Get(), change.mStartRotation)) {
        std::swap(change.mStartRotation, change.mEndRotation);
    }
    mOccupantManager->UpdateOccupantPosition(change.mOccupant.Get());
    return true;
}

// ---- cTSUserToolPlopNeighborhoodObject (0xdeb5d4, 0xf0 bytes) ---------------------------------------------------

// 0x6b1887
cTSUserToolPlopNeighborhoodObject::cTSUserToolPlopNeighborhoodObject()
    : mInitialized(false),
      mDeleteMode(false),
      mRotation(0.0f),
      mRotating(false),
      mMovingExisting(false),
      mMessageIds(),
      mPlopNeighborhood(nullptr),
      mPlopTerrain(nullptr),
      mOccupantManager(nullptr),
      mOccupant(nullptr),
      mUndoManager(nullptr),
      mPendingUndo(nullptr)
{
    new (&mProduct) ProductRef();
    mRandom.ConstructAt(UINT32_MAX, kCtorRandomSeedSite);
    mMessageIds.insert(kMsgLotDragState);
}

// 0x6b1920
cTSUserToolPlopNeighborhoodObject::~cTSUserToolPlopNeighborhoodObject()
{
    if (mInitialized) {
        cTSUserToolPlopNeighborhoodObject::Shutdown();
    }
    if (mPendingUndo != nullptr) {
        mPendingUndo->Release();
    }
    if (mUndoManager != nullptr) {
        mUndoManager->Release();
    }
    if (mOccupant != nullptr) {
        mOccupant->Release();
    }
    mProduct.~ProductRef();
    if (mOccupantManager != nullptr) {
        mOccupantManager->Release();
    }
    if (mPlopTerrain != nullptr) {
        mPlopTerrain->Release();
    }
    if (mPlopNeighborhood != nullptr) {
        mPlopNeighborhood->Release();
    }
}

// 0x6b1a95
cTSUserToolPlopNeighborhoodObject *__cdecl cTSUserToolPlopNeighborhoodObject::Create()
{
    return new cTSUserToolPlopNeighborhoodObject();
}

// 0x6b1a10
bool cTSUserToolPlopNeighborhoodObject::UnidentifiedSlot3(uint32_t message)
{
    return DoMessage(reinterpret_cast<void *>(message));
}

// 0x6b1a10
bool cTSUserToolPlopNeighborhoodObject::DoMessage(void *message)
{
    if (message == nullptr) {
        return false;
    }
    auto *const msg = static_cast<cIGZMessage2 *>(message);
    cRZAutoRefCount<cIGZMessage2Standard> stdMsg;
    if (msg->QueryInterface(cIGZMessage2Standard::kIid, stdMsg.AsPPVoid()) &&
        msg->GetType() == kMsgLotDragState) {
        // Matches cTSNHoodUserToolBase::HandleLotDragFlag (0x79ab67).
        if (stdMsg->GetData1() != 1u) {
            mLotDragStarted = false;
            ClearSelectionHighlight();
        }
        return true;
    }
    return false;
}

// 0x6b1ad0
bool cTSUserToolPlopNeighborhoodObject::Init(uint32_t a1)
{
    cTSNHoodUserToolBase::Init(a1);
    AssignSlot(mOccupant, static_cast<cITSNHoodOccupant *>(nullptr));
    mCursorWorldPos[0] = 0.0f;
    mCursorWorldPos[1] = 0.0f;
    mPlacing = false;
    mRotating = false;

    cITSGlobals *const globals = TSGlobals();
    AssignSlot(mPlopNeighborhood, globals->GetNeighborhood());
    mHoodWidth = mPlopNeighborhood->GetWidth();
    mHoodHeight = mPlopNeighborhood->GetHeight();
    mWorldWidth = static_cast<float>(static_cast<int32_t>(mHoodWidth)) * kTileSize;
    mWorldHeight = static_cast<float>(static_cast<int32_t>(mHoodHeight)) * kTileSize;

    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    AssignSlot(mUndoManager, static_cast<cITSUserToolUndoManager *>(toolbar->GetUndoManager()));
    AssignSlot(mPlopTerrain, globals->GetNeighborhoodTerrain());
    AssignSlot(mOccupantManager, static_cast<cITSNHoodOccupantManager *>(globals->GetOccupantManager()));

    SetLotToolDisabled(false);
    mProduct.Assign(nullptr);
    if (a1 != 0) {
        const uint32_t *const guidPtr =
            As<cIPlopToolConfigView>(reinterpret_cast<cIGZUnknown *>(a1))->GetObjectGuidPtr();
        SelectProduct(*guidPtr);
    }
    if (mProduct.Get() != nullptr) {
        CreatePreviewFromProduct();
    }
    mMessageIds.AddNotifications(reinterpret_cast<cIGZMessageTarget2 *>(this), nullptr);
    mInitialized = true;
    return true;
}

// 0x6b2ad1
bool cTSUserToolPlopNeighborhoodObject::Shutdown()
{
    if (!mInitialized) {
        return true;
    }
    mMessageIds.RemoveNotifications(reinterpret_cast<cIGZMessageTarget2 *>(this), nullptr);
    SetLotToolDisabled(false);
    if (mMovingExisting) {
        RestoreMovingOccupant();
        AssignSlot(mOccupant, static_cast<cITSNHoodOccupant *>(nullptr));
    }
    if (!mPlacing) {
        AssignSlot(mOccupant, static_cast<cITSNHoodOccupant *>(nullptr));
    }
    CancelPlacement();
    if (mPendingUndo != nullptr) {
        mPendingUndo->Shutdown();
        AssignSlot(mPendingUndo, static_cast<cITSUserToolUndoable *>(nullptr));
    }
    AssignSlot(mUndoManager, static_cast<cITSUserToolUndoManager *>(nullptr));
    AssignSlot(mPlopTerrain, static_cast<cITSNHoodTerrain *>(nullptr));
    AssignSlot(mOccupantManager, static_cast<cITSNHoodOccupantManager *>(nullptr));
    cTSNHoodUserToolBase::Shutdown();
    mInitialized = false;
    return true;
}

// 0x6b1f9a
uint32_t cTSUserToolPlopNeighborhoodObject::UnidentifiedSlot10(uint32_t a1, uint32_t a2)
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
        if (mMovingExisting) {
            RestoreMovingOccupant();
        }
        CancelPlacement();
        return 1;
    }
    if (msgType == kMsgRotateObject) {
        if (mOccupant == nullptr || !mPlacing) {
            return 0;
        }
        const int32_t dir = static_cast<int32_t>(msg->GetData1());
        float rot = mRotation + (dir > 0 ? kRotateStepDeg : -kRotateStepDeg);
        mRotation = rot;
        if (rot < 0.0f) {
            rot += kFullCircleDeg;
            mRotation = rot;
        } else if (rot > kFullCircleDeg) {
            rot -= kFullCircleDeg;
            mRotation = rot;
        }
        ApplyRotation(rot, true);
        UpdatePlacementHighlight();
        return 1;
    }
    if (msgType == kMsgDeleteObject) {
        if (!mPlacing) {
            return 0;
        }
        if (mMovingExisting) {
            RecordUndoAction(mOccupant, 4u);
        }
        CancelPlacement();
        return 1;
    }
    return 0;
}

// 0x6b2b78
void cTSUserToolPlopNeighborhoodObject::UnidentifiedSlot11(uint32_t a1)
{
    const uint16_t mode = static_cast<uint16_t>(a1);
    if (mode == 1u) {
        mDeleteMode = false;
    } else if (mode == 2u) {
        mDeleteMode = true;
    }
}

// 0x6b1aca
uint32_t cTSUserToolPlopNeighborhoodObject::UnidentifiedSlot15()
{
    return kClassId;
}

// 0x6b2145
uint32_t cTSUserToolPlopNeighborhoodObject::OnMouseEventInternal(uint32_t, uint32_t eventType, const int32_t *pos)
{
    float worldXY[2] = {};
    if (!PickGround(pos[0], pos[1], worldXY)) {
        return 0;
    }
    if (eventType == 3u) {
        OnMouseMove(pos, worldXY);
    } else if (eventType == 4u) {
        OnMouseDown(worldXY);
    } else if (eventType == 5u) {
        OnMouseUp(worldXY);
    } else {
        return 0;
    }
    return 1;
}

// 0x6b1c05
void cTSUserToolPlopNeighborhoodObject::CreatePreviewFromProduct()
{
    auto *const product = reinterpret_cast<cITSProductNeighborhoodObject *>(mProduct.Get());
    if (product == nullptr) {
        AssignSlot(mOccupant, static_cast<cITSNHoodOccupant *>(nullptr));
        return;
    }
    const uint32_t kind = As<cIProductNHoodPlacementView>(product)->GetProductKind();
    if (kind == 0u) {
        cRZAutoRefCount<cITSNHoodFloraOccupant> flora(
            static_cast<cITSNHoodFloraOccupant *>(mOccupantManager->CreateFloraOccupant()));
        flora->SetProduct(product);
        AssignSlot(mOccupant, flora->AsOccupant());
    } else if (kind >= 1u && kind <= 4u) {
        cRZAutoRefCount<cITSNHoodPropOccupant> prop(
            static_cast<cITSNHoodPropOccupant *>(mOccupantManager->CreatePropOccupant()));
        prop->SetProduct(product);
        AssignSlot(mOccupant, prop->AsOccupant());
    }
    if (mOccupant != nullptr) {
        mPlacing = true;
        SetLotToolDisabled(true);
        mMovingExisting = false;
        UpdatePreviewPosition(mCursorWorldPos, false);
        ApplyRotation(mRotation, false);
        mOccupantManager->AddOccupant(mOccupant);
        mSceneGraphWin->SetCursor(kCursorGrab);
    }
}

// 0x6b1d5f
bool cTSUserToolPlopNeighborhoodObject::CanPlaceOccupant(std::vector<cTSNHoodPlacementError> *outErrors)
{
    if (mOccupant == nullptr) {
        return false;
    }
    int32_t tileBounds[4] = {};
    mOccupant->GetTileBounds(tileBounds);
    float worldPos[3] = {};
    mOccupant->GetPosition(worldPos);
    cITSProductNeighborhoodObject *const product = mOccupant->GetCatalogResource();
    if (product == nullptr) {
        return true;
    }

    auto *const prodView = As<cIProductNHoodPlacementView>(product);
    const uint32_t placementType = prodView->GetPlacementType();
    if ((prodView->GetForceLotCheck() || !prodView->GetAllowLotOverlap()) &&
        mPlopNeighborhood->FindLotOverlapping(tileBounds) != nullptr) {
        if (outErrors != nullptr) {
            outErrors->push_back({kErrLotOverlap, {worldPos[0], worldPos[1], worldPos[2]}});
        }
        return false;
    }

    if (placementType == kPlacementTypeLand) {
        for (int32_t y = tileBounds[1]; y < tileBounds[3]; ++y) {
            for (int32_t x = tileBounds[0]; x < tileBounds[2]; ++x) {
                if (!mPlopTerrain->IsCellAboveWater(static_cast<uint32_t>(x), static_cast<uint32_t>(y))) {
                    if (outErrors != nullptr) {
                        outErrors->push_back({kErrNeedsLand, {worldPos[0], worldPos[1], worldPos[2]}});
                    }
                    return false;
                }
            }
        }
    } else if (placementType == kPlacementTypeWater) {
        for (int32_t y = tileBounds[1]; y < tileBounds[3]; ++y) {
            for (int32_t x = tileBounds[0]; x < tileBounds[2]; ++x) {
                if (!mPlopTerrain->IsCellUnderWater(static_cast<uint32_t>(x), static_cast<uint32_t>(y))) {
                    if (outErrors != nullptr) {
                        outErrors->push_back({kErrNeedsWater, {worldPos[0], worldPos[1], worldPos[2]}});
                    }
                    return false;
                }
            }
        }
    }

    if (!prodView->GetAllowOccOverlap()) {
        ServiceRefVector found{};
        ServiceRefVectorGuard guard{found};
        if (mOccupantManager->FindOccupantsInRect(tileBounds, kFindOccupantsMask, &found)) {
            float minPt[2] = {};
            float maxPt[2] = {};
            mOccupant->GetBounds(minPt, maxPt);
            for (void *const *it = found.mFirst; it < found.mLast; ++it) {
                auto *const other = static_cast<cITSNHoodOccupant *>(*it);
                if (other->IntersectsBounds(minPt, maxPt)) {
                    if (outErrors != nullptr) {
                        outErrors->push_back({kErrOccupantOverlap, {worldPos[0], worldPos[1], worldPos[2]}});
                    }
                    return false;
                }
            }
        }
    }
    return true;
}

// 0x6b20ae
void cTSUserToolPlopNeighborhoodObject::RecordUndoAction(cITSNHoodOccupant *occupant, uint32_t kind)
{
    if (occupant == nullptr) {
        return;
    }
    if (mPendingUndo == nullptr) {
        mUndoManager->CreateUndoable(cTSUserToolUndoableNHoodObject::kClassId, &mPendingUndo);
    }
    auto *const undoObj = static_cast<cTSUserToolUndoableNHoodObject *>(mPendingUndo);
    switch (kind) {
    case 0u:
        undoObj->RecordPlace(occupant);
        break;
    case 1u:
        undoObj->RecordDelete(occupant);
        break;
    case 2u:
        undoObj->RecordMoveStart(occupant);
        return;
    case 3u:
        undoObj->RecordMoveEnd(occupant);
        break;
    case 4u:
        undoObj->CancelMove(occupant);
        break;
    default:
        return;
    }
    mUndoManager->PushAndDo(mPendingUndo);
    if (mPendingUndo != nullptr) {
        cITSUserToolUndoable *const old = mPendingUndo;
        mPendingUndo = nullptr;
        old->Release();
    }
}

// 0x6b21a9
void cTSUserToolPlopNeighborhoodObject::NotifyOccupantChanged()
{
    if (mOccupant == nullptr) {
        return;
    }
    mOccupantManager->UpdateOccupantPosition(mOccupant);
    PostOccupantMessage(kMsgOccupantChanged, false, 0u, mOccupant);
}

// 0x6b2256
void cTSUserToolPlopNeighborhoodObject::CommitPlacement()
{
    if (mOccupant == nullptr) {
        return;
    }
    RecordUndoAction(mOccupant, mMovingExisting ? 3u : 0u);
    AssignSlot(mOccupant, static_cast<cITSNHoodOccupant *>(nullptr));
    mPlacing = false;
    SetLotToolDisabled(false);
    mRotating = false;
    mMovingExisting = false;
    mSceneGraphWin->SetCursor(kCursorDefault);
}

// 0x6b22ab
void cTSUserToolPlopNeighborhoodObject::OnMouseDown(const float *worldPos)
{
    if (!mPlacing) {
        if (mOccupant != nullptr) {
            mSceneGraphWin->SetCursor(kCursorGrab);
        }
        return;
    }
    mRotating = true;
    mRotateAnchorPos[0] = worldPos[0];
    mRotateAnchorPos[1] = worldPos[1];
    UpdatePreviewPosition(worldPos, true);
    UpdatePlacementHighlight();
}

// 0x6b22fd
void cTSUserToolPlopNeighborhoodObject::OnMouseMove(const int32_t *screenPos, const float *worldPos)
{
    if (mSceneGraphWin == nullptr) {
        return;
    }
    if (!mPlacing) {
        cIGZUnknown *rawPicked = nullptr;
        const bool pickedOk = PickOccupant(screenPos, &rawPicked);
        UnknownReleaseGuard pickedGuard{rawPicked};
        if (pickedOk) {
            auto *const occ = static_cast<cITSNHoodOccupant *>(rawPicked);
            if ((occ->GetOccupantType() & kOccupantRoadMask) == 0u) {
                AssignSlot(mOccupant, occ);
                mSceneGraphWin->SetCursor(kCursorHover);
                return;
            }
        }
        mSceneGraphWin->SetCursor(kCursorDefault);
        AssignSlot(mOccupant, static_cast<cITSNHoodOccupant *>(nullptr));
        return;
    }
    if (mRotating) {
        const float dx = worldPos[0] - mRotateAnchorPos[0];
        const float dy = worldPos[1] - mRotateAnchorPos[1];
        if (std::fabs(dx) + std::fabs(dy) >= kDragRotateThreshold) {
            const float angle = static_cast<float>(std::atan2(static_cast<double>(dy), static_cast<double>(dx)));
            mRotation = ((angle + kPiFloat) * kHalfCircleDeg) / kPiFloat;
        }
        ApplyRotation(mRotation, true);
    } else {
        UpdatePreviewPosition(worldPos, true);
    }
    UpdatePlacementHighlight();
}

// 0x6b2464
void cTSUserToolPlopNeighborhoodObject::OnMouseUp(const float *worldPos)
{
    mRotating = false;
    if (mOccupant == nullptr) {
        return;
    }
    if (!(worldPos[0] > 0.0f && worldPos[1] > 0.0f && worldPos[0] < mWorldWidth && worldPos[1] < mWorldHeight)) {
        return;
    }
    if (!mPlacing) {
        mPlacing = true;
        SetLotToolDisabled(true);
        if (mProduct.Get() == nullptr) {
            mMovingExisting = true;
            SaveMovingOccupantState();
            RecordUndoAction(mOccupant, 2u);
        }
        return;
    }

    std::vector<cTSNHoodPlacementError> errors;
    if (!CanPlaceOccupant(&errors)) {
        PlaySoundKey(ts2_rva_10de540);
        // Matches cTSUserToolBase::RemoveAllTooltips (0x78d745).
        if (mSceneGraphWin != nullptr) {
            mSceneGraphWin->RemoveAllTooltips();
        }
        // Matches cTSNHoodUserToolBase::ShowValidationErrors (0x79ac10) / ShowValidationError (0x79abb6) /
        // ShowWorldTooltip (0x79ab7d).
        for (const cTSNHoodPlacementError &err : errors) {
            cTSString text;
            text.Construct(kStrTablePlacementError, static_cast<uint16_t>(err.mStringEntry), kStringGroupUI,
                           cTSString::kStringTableType);
            if (mSceneGraphWin != nullptr && !text.mString.mString.empty()) {
                mSceneGraphWin->AddTooltip(err.mWorldPos, text.AsInterface(), kTooltipDurationMs, 0, nullptr, 0);
            }
            text.Destruct();
        }
        return;
    }
    if (mDeleteMode) {
        if (mMovingExisting) {
            RecordUndoAction(mOccupant, 4u);
        }
        CancelPlacement();
        return;
    }
    CommitPlacement();
    PlaySoundKey(ts2_rva_10de604);
    if (mProduct.Get() != nullptr) {
        CreatePreviewFromProduct();
    }
}

// 0x6b25da
void cTSUserToolPlopNeighborhoodObject::CancelPlacement()
{
    if (mOccupant != nullptr) {
        if (mOccupantManager != nullptr) {
            mOccupantManager->RemoveOccupant(mOccupant);
        }
        AssignSlot(mOccupant, static_cast<cITSNHoodOccupant *>(nullptr));
    }
    mProduct.Assign(nullptr);
    mPlacing = false;
    mMovingExisting = false;
    SetLotToolDisabled(false);
    mRotating = false;
    if (mSceneGraphWin != nullptr) {
        mSceneGraphWin->SetCursor(kCursorDefault);
    }
}

// 0x6b263c
void cTSUserToolPlopNeighborhoodObject::RestoreMovingOccupant()
{
    if (!mMovingExisting) {
        return;
    }
    if (mOccupant != nullptr) {
        mOccupant->SetPosition(mSavedPos);
        // ORIGINAL-BUG: 0x6b267b calls slot 4 (GetLayer: 0=flora, 3=prop) instead of slot 3 (GetOccupantType:
        // 1=flora, 8=prop), so neither rotation-restore branch runs for real flora/prop occupants.
        const uint32_t occType = mOccupant->GetLayer();
        if (occType == kOccupantTypeProp) {
            cRZAutoRefCount<cITSNHoodPropOccupant> prop;
            if (mOccupant->QueryInterface(cITSNHoodPropOccupant::kIid, prop.AsPPVoid())) {
                prop->SetRotation(mSavedRotation);
            }
        } else if (occType == kOccupantTypeFlora) {
            cRZAutoRefCount<cITSNHoodFloraOccupant> flora;
            if (mOccupant->QueryInterface(cITSNHoodFloraOccupant::kIid, flora.AsPPVoid())) {
                flora->SetRotation(mSavedRotation);
            }
        }
        NotifyOccupantChanged();
        AssignSlot(mOccupant, static_cast<cITSNHoodOccupant *>(nullptr));
    }
    mMovingExisting = false;
}

// 0x6b272e
void cTSUserToolPlopNeighborhoodObject::SaveMovingOccupantState()
{
    if (mOccupant == nullptr || !mMovingExisting) {
        return;
    }
    mOccupant->GetPosition(mSavedPos);
    cRZAutoRefCount<cITSNHoodPropOccupant> prop;
    cRZAutoRefCount<cITSNHoodFloraOccupant> flora;
    if (mOccupant->QueryInterface(cITSNHoodPropOccupant::kIid, prop.AsPPVoid())) {
        mSavedRotation = prop->GetRotation();
    } else if (mOccupant->QueryInterface(cITSNHoodFloraOccupant::kIid, flora.AsPPVoid())) {
        mSavedRotation = flora->GetRotation();
    }
}

// 0x6b27f9
void cTSUserToolPlopNeighborhoodObject::SelectProduct(uint32_t guid)
{
    mProduct.Assign(TSGlobals()->GetCatalog()->FindExtra(guid));
}

// 0x6b2826
void cTSUserToolPlopNeighborhoodObject::UpdatePreviewPosition(const float *worldPos, bool notify)
{
    if (mOccupant == nullptr) {
        return;
    }
    mCursorWorldPos[0] = worldPos[0];
    mCursorWorldPos[1] = worldPos[1];
    const float groundZ = mPlopTerrain->GetInterpolatedHeight(worldPos[0], worldPos[1]);
    float newPos[3] = {worldPos[0], worldPos[1], groundZ};

    cITSProductNeighborhoodObject *const product = mOccupant->GetCatalogResource();
    if (product != nullptr) {
        const uint32_t placementType = As<cIProductNHoodPlacementView>(product)->GetPlacementType();
        if (placementType == kPlacementTypeWater) {
            const float waterZ = mPlopTerrain->GetWaterLevel();
            newPos[2] = (groundZ > waterZ) ? groundZ : waterZ;
        } else if (placementType == kPlacementTypeLand) {
            const float waterZ = mPlopTerrain->GetWaterLevel();
            if (waterZ > groundZ) {
                newPos[2] = waterZ;
            }
        }
    }

    float curPos[3] = {};
    mOccupant->GetPosition(curPos);
    if (FloatDiffersUlps(newPos[0], curPos[0]) || FloatDiffersUlps(newPos[1], curPos[1]) ||
        FloatDiffersUlps(newPos[2], curPos[2])) {
        mOccupant->SetPosition(newPos);
        if (notify) {
            NotifyOccupantChanged();
        }
    }
}

// 0x6b29ff
void cTSUserToolPlopNeighborhoodObject::ApplyRotation(float, bool notify)
{
    if (mOccupant == nullptr) {
        return;
    }
    const uint32_t layer = mOccupant->GetLayer();
    if (layer == kLayerProp) {
        cRZAutoRefCount<cITSNHoodPropOccupant> prop;
        if (mOccupant->QueryInterface(cITSNHoodPropOccupant::kIid, prop.AsPPVoid())) {
            prop->SetRotation(mRotation);
        }
    } else if (layer == kLayerFlora) {
        cRZAutoRefCount<cITSNHoodFloraOccupant> flora;
        if (mOccupant->QueryInterface(cITSNHoodFloraOccupant::kIid, flora.AsPPVoid())) {
            flora->SetRotation(mRotation);
        }
    }
    if (notify) {
        NotifyOccupantChanged();
    }
}

// 0x6b2b94
void cTSUserToolPlopNeighborhoodObject::UpdatePlacementHighlight()
{
    const bool valid = CanPlaceOccupant(nullptr);
    if (mOccupant == nullptr) {
        return;
    }
    if (!valid) {
        PostOccupantMessage(kMsgOccupantHighlight, true, kHighlightInvalidColor, mOccupant);
    } else {
        PostOccupantMessage(kMsgOccupantUnhighlight, false, 0u, mOccupant);
    }
}

// ---- Adapters ---------------------------------------------------------------------------------------------------

void __fastcall cTSUserToolUndoableNHoodObjectAdapters::CancelMove(cTSUserToolUndoableNHoodObject *self, void *,
                                                                   cITSNHoodOccupant *occupant)
{
    self->cTSUserToolUndoableNHoodObject::CancelMove(occupant);
}

void __fastcall cTSUserToolUndoableNHoodObjectAdapters::RecordPlace(cTSUserToolUndoableNHoodObject *self, void *,
                                                                    cITSNHoodOccupant *occupant)
{
    self->cTSUserToolUndoableNHoodObject::RecordPlace(occupant);
}

void __fastcall cTSUserToolUndoableNHoodObjectAdapters::RecordMoveStart(cTSUserToolUndoableNHoodObject *self, void *,
                                                                        cITSNHoodOccupant *occupant)
{
    self->cTSUserToolUndoableNHoodObject::RecordMoveStart(occupant);
}

void __fastcall cTSUserToolUndoableNHoodObjectAdapters::RecordMoveEnd(cTSUserToolUndoableNHoodObject *self, void *,
                                                                      cITSNHoodOccupant *occupant)
{
    self->cTSUserToolUndoableNHoodObject::RecordMoveEnd(occupant);
}

void __fastcall cTSUserToolUndoableNHoodObjectAdapters::RecordDelete(cTSUserToolUndoableNHoodObject *self, void *,
                                                                     cITSNHoodOccupant *occupant)
{
    self->cTSUserToolUndoableNHoodObject::RecordDelete(occupant);
}

cTSUserToolPlopNeighborhoodObject *__fastcall cTSUserToolPlopNeighborhoodObjectAdapters::Construct(
    cTSUserToolPlopNeighborhoodObject *self, void *)
{
    return new (self) cTSUserToolPlopNeighborhoodObject();
}

void __fastcall cTSUserToolPlopNeighborhoodObjectAdapters::Destruct(cTSUserToolPlopNeighborhoodObject *self, void *)
{
    self->cTSUserToolPlopNeighborhoodObject::~cTSUserToolPlopNeighborhoodObject();
}

cTSUserToolPlopNeighborhoodObject *__fastcall cTSUserToolPlopNeighborhoodObjectAdapters::DeletingDestructor(
    cTSUserToolPlopNeighborhoodObject *self, void *, uint32_t flags)
{
    self->cTSUserToolPlopNeighborhoodObject::~cTSUserToolPlopNeighborhoodObject();
    if (flags & 1) ::operator delete(self, sizeof(cTSUserToolPlopNeighborhoodObject));
    return self;
}

bool __fastcall cTSUserToolPlopNeighborhoodObjectAdapters::DoMessage(cTSUserToolPlopNeighborhoodObject *self, void *,
                                                                     void *message)
{
    return self->cTSUserToolPlopNeighborhoodObject::DoMessage(message);
}

bool __fastcall cTSUserToolPlopNeighborhoodObjectAdapters::Init(cTSUserToolPlopNeighborhoodObject *self, void *,
                                                                uint32_t a1)
{
    return self->cTSUserToolPlopNeighborhoodObject::Init(a1);
}

bool __fastcall cTSUserToolPlopNeighborhoodObjectAdapters::Shutdown(cTSUserToolPlopNeighborhoodObject *self, void *)
{
    return self->cTSUserToolPlopNeighborhoodObject::Shutdown();
}

uint32_t __fastcall cTSUserToolPlopNeighborhoodObjectAdapters::UnidentifiedSlot10(
    cTSUserToolPlopNeighborhoodObject *self, void *, uint32_t a1, uint32_t a2)
{
    return self->cTSUserToolPlopNeighborhoodObject::UnidentifiedSlot10(a1, a2);
}

void __fastcall cTSUserToolPlopNeighborhoodObjectAdapters::UnidentifiedSlot11(cTSUserToolPlopNeighborhoodObject *self,
                                                                              void *, uint32_t a1)
{
    self->cTSUserToolPlopNeighborhoodObject::UnidentifiedSlot11(a1);
}

uint32_t __fastcall cTSUserToolPlopNeighborhoodObjectAdapters::UnidentifiedSlot15(
    cTSUserToolPlopNeighborhoodObject *self, void *)
{
    return self->cTSUserToolPlopNeighborhoodObject::UnidentifiedSlot15();
}

uint32_t __fastcall cTSUserToolPlopNeighborhoodObjectAdapters::OnMouseEventInternal(
    cTSUserToolPlopNeighborhoodObject *self, void *, uint32_t flags, uint32_t eventType, const int32_t *pos)
{
    return self->cTSUserToolPlopNeighborhoodObject::OnMouseEventInternal(flags, eventType, pos);
}

void __fastcall cTSUserToolPlopNeighborhoodObjectAdapters::CreatePreviewFromProduct(
    cTSUserToolPlopNeighborhoodObject *self, void *)
{
    self->cTSUserToolPlopNeighborhoodObject::CreatePreviewFromProduct();
}

bool __fastcall cTSUserToolPlopNeighborhoodObjectAdapters::CanPlaceOccupant(
    cTSUserToolPlopNeighborhoodObject *self, void *, std::vector<cTSNHoodPlacementError> *outErrors)
{
    return self->cTSUserToolPlopNeighborhoodObject::CanPlaceOccupant(outErrors);
}

void __fastcall cTSUserToolPlopNeighborhoodObjectAdapters::RecordUndoAction(cTSUserToolPlopNeighborhoodObject *self,
                                                                            void *, cITSNHoodOccupant *occupant,
                                                                            uint32_t kind)
{
    self->cTSUserToolPlopNeighborhoodObject::RecordUndoAction(occupant, kind);
}

void __fastcall cTSUserToolPlopNeighborhoodObjectAdapters::NotifyOccupantChanged(
    cTSUserToolPlopNeighborhoodObject *self, void *)
{
    self->cTSUserToolPlopNeighborhoodObject::NotifyOccupantChanged();
}

void __fastcall cTSUserToolPlopNeighborhoodObjectAdapters::CommitPlacement(cTSUserToolPlopNeighborhoodObject *self,
                                                                           void *)
{
    self->cTSUserToolPlopNeighborhoodObject::CommitPlacement();
}

void __fastcall cTSUserToolPlopNeighborhoodObjectAdapters::OnMouseDown(cTSUserToolPlopNeighborhoodObject *self, void *,
                                                                       const float *worldPos)
{
    self->cTSUserToolPlopNeighborhoodObject::OnMouseDown(worldPos);
}

void __fastcall cTSUserToolPlopNeighborhoodObjectAdapters::OnMouseMove(cTSUserToolPlopNeighborhoodObject *self, void *,
                                                                       const int32_t *screenPos, const float *worldPos)
{
    self->cTSUserToolPlopNeighborhoodObject::OnMouseMove(screenPos, worldPos);
}

void __fastcall cTSUserToolPlopNeighborhoodObjectAdapters::OnMouseUp(cTSUserToolPlopNeighborhoodObject *self, void *,
                                                                     const float *worldPos)
{
    self->cTSUserToolPlopNeighborhoodObject::OnMouseUp(worldPos);
}

void __fastcall cTSUserToolPlopNeighborhoodObjectAdapters::CancelPlacement(cTSUserToolPlopNeighborhoodObject *self,
                                                                           void *)
{
    self->cTSUserToolPlopNeighborhoodObject::CancelPlacement();
}

void __fastcall cTSUserToolPlopNeighborhoodObjectAdapters::RestoreMovingOccupant(
    cTSUserToolPlopNeighborhoodObject *self, void *)
{
    self->cTSUserToolPlopNeighborhoodObject::RestoreMovingOccupant();
}

void __fastcall cTSUserToolPlopNeighborhoodObjectAdapters::SaveMovingOccupantState(
    cTSUserToolPlopNeighborhoodObject *self, void *)
{
    self->cTSUserToolPlopNeighborhoodObject::SaveMovingOccupantState();
}

void __fastcall cTSUserToolPlopNeighborhoodObjectAdapters::SelectProduct(cTSUserToolPlopNeighborhoodObject *self,
                                                                         void *, uint32_t guid)
{
    self->cTSUserToolPlopNeighborhoodObject::SelectProduct(guid);
}

void __fastcall cTSUserToolPlopNeighborhoodObjectAdapters::UpdatePreviewPosition(
    cTSUserToolPlopNeighborhoodObject *self, void *, const float *worldPos, bool notify)
{
    self->cTSUserToolPlopNeighborhoodObject::UpdatePreviewPosition(worldPos, notify);
}

void __fastcall cTSUserToolPlopNeighborhoodObjectAdapters::ApplyRotation(cTSUserToolPlopNeighborhoodObject *self,
                                                                         void *, float degrees, bool notify)
{
    self->cTSUserToolPlopNeighborhoodObject::ApplyRotation(degrees, notify);
}

void __fastcall cTSUserToolPlopNeighborhoodObjectAdapters::UpdatePlacementHighlight(
    cTSUserToolPlopNeighborhoodObject *self, void *)
{
    self->cTSUserToolPlopNeighborhoodObject::UpdatePlacementHighlight();
}
