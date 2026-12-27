// cTSUserToolObject (src/ts/cTSUserToolObject.h): making the tool, the messages it hears, the mouse, and the questions about
// what may be picked up or placed. Built for size, as the original is.
#include "ts/cTSUserToolObject.h"

#include "app/AppServices2.h"
#include "cas/cTSModelMaterialEntry.h"
#include "game/vtable.h"
#include "gz/cGZAny.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cHitTrackPlayerServices.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/AttributeTable.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cIGZVariant.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cTSObject.h"
#include "rz/RZMessageServer.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "sg/DesignMode.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SgSystemService.h"
#include "sg/cFloorManager.h"
#include "sg/cITSSGSystem.h"
#include "sg/cObject.h"
#include "sg/cSceneManager.h"
#include "ts/ObjectParts.h"
#include "ts/ObjectPlacementPermissions.h"
#include "ts/ObjectToolQueries.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cTSSimSystem.h"
#include "ts/cTSUserToolPlopNeighborhoodObject.h" // ui_build_garden_plop
#include "ui/ObjectRewards.h"
#include "ui/RewardProducts.h"
#include "ui/cTSMainToolbar.h"
#include "world/ObjectPlacement.h"
#include "world/ObjectPlacementRules.h"
#include "world/RoofMath.h" // FloorToInt
#include "world/WorldHeights.h"
#include "world/WorldTileMath.h"

#include <cmath>
#include <cstdlib>
#include <new>

using Object = ifaces::cTSObject;
using objectparts::PartRef;

namespace {

// What the message server tells the tool.
enum HeardMessage : uint32_t {
    kObjectDeleted = 0x82,          // data 1: its id
    kMaterialsShown = 0xcc5b52e5,   // the catalogue shows a product in these design materials
    kUseSelectedItem = 0xcc7ab5ae,  // the inventory takes what the tool has in hand
    kItemReturned = 0x4f73c38f,     // it went back to the inventory
};

// The key commands of slot 10.
enum KeyCommand : uint32_t {
    kRotate = 0xacb3a629, // data 1: above 0 one way, else the other
    kRotateReleased = 0x2fe3c0ce,
    kDelete = 0xecb3fb43,
    kCancel = 0x8ca297e2,
    kNextSlot = 0x7075d7eb, // of what stands under the object
    kRaise = 0x751487e9,
    kLower = 0x751487f5,
    kToggleQuarterTiles = 0xb1265ef3,
};

enum MouseEvent : uint32_t { kMouseMoved = 3, kButtonDown = 4, kButtonUp = 5 };

constexpr uint32_t kLeaveToolMessage = 0xac4dffc4; // data 1: the class of the tool that is left, or to go to
constexpr uint32_t kFireplaceTool = 0x2b607fe7;
constexpr uint32_t kElevatorTool = 0xf02c1336;

constexpr uint32_t kMovabilityAttribute = 0x2b;
constexpr uint32_t kCannotBePickedUp = 0x20;
constexpr uint32_t kUnidentified71Attribute = 0x71; // UNKNOWN: 0x67bc92 reads it; when it is not 0 the object may be picked up in another apartment too
constexpr uint32_t kSoldOnceFlags = 0x2e;           // of the attribute table
constexpr uint32_t kInSeriesField = 0x60;           // of the definition

constexpr int32_t kFacings = 8;
constexpr int32_t kQuarterTurns = 4;
constexpr float kHeightStep = 0.1f;
constexpr int32_t kDragDistance = 16; // pixels
constexpr float kQuartersPerRadian = 0.63661975f;
constexpr float kGridScale = 16.0f;

cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

// Asks for another tool, or none.
void PostLeaveTool(uint32_t toolClass)
{
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    if (!message) return;
    message->SetType(kLeaveToolMessage);
    message->SetData1(toolClass);
    message->SetData2(0);
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(message.Get(), false);
}

bool TurnsByEighths()
{
    gz::AnyBoolean allowed(false);
    ScopedRef settings;
    as2::AcquireTestingService(settings);
    if (settings.mObject) {
        const GZServiceString key("allow45DegreeAngleOfRotation");
        static_cast<cIGZPropertyManagerString *>(settings.mObject)->GetPropertySet()->GetPropertyValue(&key, &allowed);
    }
    settings.ReleaseObject();
    return allowed.mValue != 0;
}

bool IsUnderDeck(const float *position)
{
    worldmath::TileQuadrant tile;
    worldmath::PositionToTileQuadrant(&tile, position);
    return worldheights::IsLevelBelowDeckFoundation(&tile);
}

template <class T> void CloseUndoable(cRZAutoRefCount<T> &undoable)
{
    if (!undoable) return;
    undoable->Commit();
    undoable->Shutdown();
    undoable = nullptr;
}

} // namespace

// ---- making it ----

// 0x6799ae
cTSUserToolObject::cTSUserToolObject()
    : mPosition{-1.0f, -1.0f, 0}, mSnappedPosition{-1.0f, -1.0f, 0}, mGrabScreenX(0), mGrabScreenY(0), mGrabOffset{},
      mCameraNotch(2), mObjectGuid(0), mLinkedObjectGuid(0), mCursorFacing(-1), mTurnedByDrag(false), mReleasePlaces(false),
      mPlacingNew(false), mPlacementFailed(false), mPickedRoofId(-1), mSlotCycle(0), mLastSlot(-1), mLastContainerId(-1),
      mPlacesMore(false), mUnidentifiedD6(false), mDefaultPattern{}, mEmptyPattern{}, mLastDoorPosition{-1.0f, -1.0f, 0},
      mLinkedObjectActive(false), mHasDefinition(false), mHasLinkedDefinition(false), mDoorOrWindowType(0),
      mRemovesDoorsAndWindows(false), mLeftInPlace(false), mPointsAtDoorOrWindow(false), mPointsAtMovable(false),
      mRotateKeyDown(false)
{
    for (const uint32_t message : {kObjectDeleted, kMaterialsShown, kUseSelectedItem, kItemReturned}) {
        mMessageIds.insert(message);
    }
}

// 0x679bd1
cTSUserToolObject::~cTSUserToolObject() noexcept = default;

// 0x67b97c
cIGZUnknown *__cdecl cTSUserToolObject::Create() { return new cTSUserToolObject; }

// 0x67b9b7
uint32_t cTSUserToolObject::UnidentifiedSlot15() { return kClassId; }

// 0x67bf1d
bool cTSUserToolObject::Init(uint32_t guid)
{
    StartListening();
    if (guid) SetObjectGuid(*reinterpret_cast<ifaces::cIGZVariant *>(guid)->AsUint32Ref());
    CreateUndoables();
    return true;
}

// The messages go to the tool's slot 3 as they would to a cIGZMessageTarget2's; it answers cITSUserTool::kMessageTargetIid.
// 0x67c132
bool cTSUserToolObject::StartListening()
{
    cTSUserToolBuyBuild::Init(0);
    mMessageIds.AddNotifications(reinterpret_cast<cIGZMessageTarget2 *>(this), nullptr);
    mMaterials.clear();
    return true;
}

// 0x67f38a
bool cTSUserToolObject::Shutdown()
{
    if (mSceneGraphWin) SetCursor(kArrowCursor);
    mMessageIds.RemoveNotifications(reinterpret_cast<cIGZMessageTarget2 *>(this), nullptr);
    CloseUndoable(mUndoable);
    CloseUndoable(mLinkedUndoable);
    CloseUndoable(mFloorUndoable);
    CloseUndoable(mHeightUndoable);
    CloseUndoable(mWallUndoable);
    CloseUndoable(mFoundationUndoable);
    CloseUndoable(mStairsUndoable);
    mMaterials.clear();
    return cTSUserToolBase::Shutdown();
}

// 0x679e41
void cTSUserToolObject::OnActivateTool()
{
    cTSUserToolGroundBased::OnActivateTool();
    if (HasActivePlacement()) {
        if (!mModel) mModel.Find(ActiveObject());
        GroundCursorPos position = mPosition;
        if (mLeftInPlace) {
            OnCursorMoved(&mPosition, true);
            position = *SnapPosition(&position, &mPosition);
        } else {
            HideModel();
        }
        SetCursor(kPlacingCursor);
        CreatePlacementIcons();
        UpdatePlacementIcons(&position);
        UserToolBuyBuildHelpers::EnableToolShortcuts(this, true);
    }
    ShowFloorGrid(true, kGridScale);
    mMaterials.clear();
    mRotateKeyDown = false;
}

// 0x67b193
void cTSUserToolObject::OnDeactivateTool()
{
    cTSUserToolGroundBased::OnDeactivateTool();
    RemoveAllTooltips();
    if (HasActivePlacement()) {
        SetPlacementValid(true);
        Object *const object = ActiveObject();
        mLeftInPlace = ObjectPlacement::ValidateInPlace(object, nullptr);
        if (mLeftInPlace) {
            object->RemoveFromContainerSlot(1, 0);
        } else {
            HideModel();
        }
        mModel.Reset();
        SetCursor(kArrowCursor);
        ClearPlacementIcons();
    }
    UserToolBuyBuildHelpers::EnableToolShortcuts(this, false);
    ShowFloorGrid(false, 0.0f);
    mMaterials.clear();
    mRotateKeyDown = false;
}

// 0x679d98
void cTSUserToolObject::UnidentifiedSlot50()
{
    CancelPlacement();
    PostLeaveTool(kClassId);
}

// 0x67e946
void cTSUserToolObject::CancelPlacement()
{
    if (!HasActivePlacement()) return;
    EndPlacement(true);
    objecttool::PostPlacementEnded();
}

// ---- what it is told ----

// 0x67b3bf
bool cTSUserToolObject::UnidentifiedSlot3(uint32_t message)
{
    if (cTSUserToolGroundBased::UnidentifiedSlot3(message)) return true;
    if (!message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> heard;
    if (!reinterpret_cast<cIGZMessage2 *>(message)->QueryInterface(cIGZMessage2Standard::kIid, heard.AsPPVoid())) return false;

    switch (heard->GetType()) {
    case kObjectDeleted: {
        const auto deleted = static_cast<int32_t>(heard->GetData1());
        const auto isOfRecord = [deleted](const cRZAutoRefCount<cTSUserToolUndoableObject> &undoable) {
            return undoable && undoable->mObject && static_cast<int16_t>(undoable->mObject->GetObjectId()) == deleted;
        };
        if (isOfRecord(mUndoable)) EndPlacement(false);
        if (isOfRecord(mLinkedUndoable)) EndPlacement(false);
        break;
    }
    case kItemReturned: EndPlacement(false); break;
    case kMaterialsShown: {
        void *const first = heard->HasData1() ? heard->GetVoid1() : nullptr;
        void *const second = heard->HasData2() ? heard->GetVoid2() : nullptr;
        UseMaterials(static_cast<cITSModelMaterialEntry *>(first), static_cast<cITSModelMaterialEntry *>(second));
        break;
    }
    case kUseSelectedItem: DeleteActiveObject(); break;
    }
    return false;
}

// 0x67c356
uint32_t cTSUserToolObject::UnidentifiedSlot10(uint32_t message, uint32_t handled)
{
    if (static_cast<uint8_t>(handled)) return 1;
    auto *const command = reinterpret_cast<cIGZMessage2Standard *>(message);
    if (!command) return 0;

    switch (command->GetType()) {
    case kRotate: {
        if (mRotateKeyDown) return 0; // the key repeats
        mRotateKeyDown = true;
        const int32_t notches = TurnsByEighths() ? 1 : 2;
        const int32_t step = static_cast<int32_t>(command->GetData1()) > 0 ? notches : -notches;
        if (!HasActivePlacement()) break;
        mCameraNotch = (mCameraNotch + step) % kFacings;
        if (Object *const object = ActiveObject()) {
            RotateBy(step);
            ShowWhetherValid(object);
        }
        return 1;
    }
    case kRotateReleased: mRotateKeyDown = false; return 0;
    case kDelete:
        if (!HasActivePlacement()) break;
        DeleteActiveObject();
        mRotateKeyDown = false;
        return 1;
    case kNextSlot:
        if (!HasActivePlacement()) break;
        ++mSlotCycle;
        ++mLastSlot;
        OnCursorMoved(&mPosition, true);
        return 1;
    case kRaise:
        if (!Raise(kHeightStep)) break;
        return 1;
    case kLower:
        if (!Raise(-kHeightStep)) break;
        return 1;
    case kCancel: // back to the ground, and then what any tool does
        if (HasActivePlacement() && (ActiveObject()->GetAttribute(kStateAttribute) & kMayBeRaised)) {
            ActiveObject()->SetHeightOffset(0.0f);
            PlaceAt(&mPosition);
        }
        break;
    case kToggleQuarterTiles: {
        cITSMainToolbar *const toolbar = Toolbar();
        toolbar->SetUnidentifiedAD(!toolbar->UnidentifiedAD());
        return 1;
    }
    }
    return cTSUserToolBuyBuild::UnidentifiedSlot10(message, 0);
}

bool cTSUserToolObject::Raise(float distance)
{
    if (!HasActivePlacement()) return false;
    Object *const object = ActiveObject();
    if (!(object->GetAttribute(kStateAttribute) & kMayBeRaised)) return false;
    object->SetHeightOffset(object->GetHeightOffset() + distance);
    PlaceAt(&mPosition);
    return true;
}

// 0x67f517
void cTSUserToolObject::UnidentifiedSlot11(uint32_t command)
{
    const bool inSeries = IsPlacedInSeries(mObjectGuid);
    const auto action = static_cast<uint16_t>(command);
    switch (action) {
    case kCommandPlace:
    case kCommandRemove: mPlacesMore = inSeries || (command & kPlaceMoreFlag); break;
    case kCommandPlaceMore:
    case kCommandRemoveMore: mPlacesMore = true; break;
    }

    switch (action) {
    case kCommandPlace:
    case kCommandPlaceMore:
        if (mDoorOrWindowType && mRemovesDoorsAndWindows) {
            CreateObjectToPlace();
            RotateTo(&mCameraNotch);
            CreatePlacementIcons();
        }
        mRemovesDoorsAndWindows = false;
        mDefaultCursor = mPointsAtMovable ? kPickUpCursor : kArrowCursor;
        break;
    case kCommandRemove:
    case kCommandRemoveMore:
        if (mDoorOrWindowType && HasActivePlacement()) CancelPlacement();
        mRemovesDoorsAndWindows = true;
        mDefaultCursor = mPointsAtDoorOrWindow ? kRemoveCursor : mPointsAtMovable ? kPickUpCursor : kArrowCursor;
        break;
    }

    if (HasActivePlacement()) {
        const bool marks = action == kCommandUnidentified5;
        if (marks != mUnidentifiedD6) {
            mUnidentifiedD6 = marks;
            objecttool::SetStateFlag80000OnParts(ActiveObject(), marks);
        }
    }
    UpdateCursor();
}

// ---- the mouse ----

// 0x67bd18
bool cTSUserToolObject::PickFloorOrTerrain(int32_t x, int32_t y, float *outPoint, bool includeUnderground)
{
    const bool picked = cTSUserToolGroundBased::PickFloorOrTerrain(x, y, outPoint, includeUnderground);
    if (Object *const object = ActiveObject()) {
        auto *const position = reinterpret_cast<nTSWorld::WorldPoint *>(outPoint);
        if ((object->GetAttribute(kPlacementAttribute) & kGoesUnderDeck) && IsUnderDeck(outPoint)) {
            PickScenePosition(x, y, position);
        }
        mPickedRoofId = PickRoofPosition(x, y, position);
    }
    return picked;
}

// 0x67bd9a
bool cTSUserToolObject::PickFloorAtLevel(int32_t x, int32_t y, int32_t targetLevel, float *outPoint)
{
    const bool picked = cTSUserToolGroundBased::PickFloorAtLevel(x, y, targetLevel, outPoint);
    Object *const object = ActiveObject();
    if (object && (object->GetAttribute(kPlacementAttribute) & kGoesUnderDeck) && IsUnderDeck(outPoint)) {
        PickScenePosition(x, y, reinterpret_cast<nTSWorld::WorldPoint *>(outPoint));
    }
    return picked;
}

// 0x67cc45
void cTSUserToolObject::OnButtonEvent(uint32_t eventType, const int32_t *pos)
{
    const int32_t held[2] = {pos[0] + mGrabScreenX, pos[1] + mGrabScreenY};
    cTSUserToolGroundBased::OnButtonEvent(eventType, held);
    switch (eventType) {
    case kMouseMoved:
        if (HasActivePlacement()) {
            if (mButtonDown) ShowDragFacing(pos);
        } else if (!mButtonDown) {
            PointAt(pos);
        }
        break;
    case kButtonDown: PressAt(pos); break;
    case kButtonUp:
        mCursorFacing = -1;
        UpdateCursor();
        if (mRemovesDoorsAndWindows) RemoveDoorOrWindowAt(pos);
        break;
    }
}

void cTSUserToolObject::ShowDragFacing(const int32_t *mouse)
{
    const int32_t dx = mouse[0] - mMouseX;
    const int32_t dy = mouse[1] - mMouseY;
    if (std::abs(dx) + std::abs(dy) <= kDragDistance) {
        mTurnedByDrag = false;
        return;
    }
    const double angle = std::atan2(static_cast<double>(dy), static_cast<double>(dx));
    const auto quarters = static_cast<float>(angle * -kQuartersPerRadian);
    // Straight down is a hair short of a whole quarter: this rounding takes it for the next one, where std::floor would not.
    mCursorFacing = nTSWorld::roof::FloorToInt(quarters) & (kQuarterTurns - 1);
    UpdateCursor();
    mTurnedByDrag = true;
    mReleasePlaces = true;
}

void cTSUserToolObject::PointAt(const int32_t *mouse)
{
    mDefaultCursor = kArrowCursor;
    nTSSG::cIObject *const model = PickObjectNear(mouse[0], mouse[1], nullptr, nullptr);
    if (!model) {
        mPointsAtDoorOrWindow = false;
        mPointsAtMovable = false;
    } else {
        Object *const object = model->GetOwner();
        mPointsAtMovable = CanPickUp(model);
        if (mPointsAtMovable) {
            mPointsAtDoorOrWindow = objecttool::DoorOrWindowTypeOfObject(object) != 0;
            mDefaultCursor = mRemovesDoorsAndWindows && mPointsAtDoorOrWindow ? kRemoveCursor : kPickUpCursor;
        } else if (IsFireplaceOrElevator(object)) {
            ChangeToFireplaceOrElevatorTool(object);
        }
        if (Toolbar()->Unidentified9F()) {
            cRZString name;
            object->GetObjectInfo()->GetNameInto(&name);
            cRZString text;
            text.Sprintf("%s [%d]", name.ToChar(), static_cast<int16_t>(object->GetObjectId()));
            RemoveAllTooltips();
            ShowTooltipAtLastMouse(&text, 0);
        }
    }
    SetCursor(mDefaultCursor);
}

void cTSUserToolObject::PressAt(const int32_t *mouse)
{
    RemoveAllTooltips();
    mMouseX = mouse[0];
    mMouseY = mouse[1];
    mReleasePlaces = HasActivePlacement();
    float hit[3];
    nTSSG::cIObject *const model = PickObjectNear(mouse[0], mouse[1], hit, nullptr);
    if (!mReleasePlaces && model && CanPickUp(model) && model->GetOwner()) {
        mPointsAtDoorOrWindow = objecttool::DoorOrWindowTypeOfObject(model->GetOwner()) != 0;
    }
    const bool removes = mRemovesDoorsAndWindows && mPointsAtDoorOrWindow; // when the button goes up
    if (!removes && !HasActivePlacement()) PickUpObjectAt(mouse[0], mouse[1]);
}

void cTSUserToolObject::RemoveDoorOrWindowAt(const int32_t *mouse)
{
    nTSSG::cIObject *const model = PickObjectNear(mouse[0], mouse[1], nullptr, nullptr);
    if (!model || !objecttool::DoorOrWindowTypeOfObject(model->GetOwner())) return;
    const bool isInHand = HasActivePlacement() &&
                          LeadObject(ActiveObject())->GetObjectId() == LeadObject(model->GetOwner())->GetObjectId();
    if (!mAptToolsDisabled && !isInHand) DeleteObjectOf(model);
}

// Not through the table: a derived tool's slot 64 is not asked.
// 0x67d33b
void cTSUserToolObject::UnidentifiedSlot55(GroundCursorPos *pos) { cTSUserToolObject::OnCursorMoved(pos, true); }

// 0x67d1b0
void cTSUserToolObject::UnidentifiedSlot56(GroundCursorPos *) { SetHandleEvent10(false); }

// 0x67d5c4
void cTSUserToolObject::UnidentifiedSlot57(void *pos)
{
    mCursorFacing = -1;
    SetHandleEvent10(true);
    if (mPlacementFailed) RemoveAllTooltips();
    if (HasActivePlacement() && mReleasePlaces) {
        const bool mayPlaceMore = CanPlaceAnother();
        uint32_t sound = ts2_rva_10de5dc;
        if (IsDoorOrWindow(ActiveObject())) {
            sound = ts2_rva_10de5fc;
        } else if (objecttool::HasDefinitionFlag45Bit2(ActiveObject())) {
            sound = ts2_rva_10de604;
        }
        if (CommitPlacement()) {
            PlayToolSound(sound);
            if (PlacesMore() && mayPlaceMore) {
                CreateObjectToPlace();
                RotateTo(&mCameraNotch);
                CreatePlacementIcons();
            } else {
                SetCursor(mDefaultCursor);
                objecttool::PostPlacementEnded();
                UserToolBuyBuildHelpers::EnableToolShortcuts(this, false);
            }
        }
    }

    mPosition = *static_cast<const GroundCursorPos *>(pos);
    // ORIGINAL-BUG: 0x67d728-0x67d76c subtracts screen-pixel offsets mGrabScreenX/Y from lot-tile coordinates mPosition.
    mPosition.x -= static_cast<float>(mGrabScreenX);
    mPosition.y -= static_cast<float>(mGrabScreenY);
    GroundCursorPos snapped;
    mSnappedPosition = *SnapPosition(&snapped, &mPosition);
    mGrabScreenX = 0;
    mGrabScreenY = 0;
}

// ---- what may be done ----

// 0x67a5b4
bool cTSUserToolObject::CanAfford(int32_t cost) { return UserToolBuyBuildHelpers::CanAfford(cost); }

// 0x67bbbd
bool cTSUserToolObject::CanPickUp(nTSSG::cIObject *model)
{
    Object *const object = model->GetOwner();
    if (!object) return false;

    mSnapState.Reset();
    bool movable = placementrules::CanDeleteObject(object, &mSnapState);
    if (object->GetAttribute(kMovabilityAttribute) & kCannotBePickedUp) {
        mSnapState.Add(ObjectPlacement::SnapErrorReport(placementrules::kCannotDelete, object, 0));
        movable = false;
    }
    if (ObjectPlacement::ObjectTraits::IsPlacementType76(object)) return false;
    if (mAptSubLotToolsDisabled && !IsFreeOfApartmentRules(object)) {
        float position[3];
        object->GetDefinitionKey(position);
        if (!placementrules::IsInListedRoom(object, position, &mDisabledObjectIds, nullptr) &&
            object->GetAttribute(kUnidentified71Attribute) == 0) {
            return false;
        }
    }
    if (mAptToolsDisabled && !IsFreeOfApartmentRules(object) &&
        UserToolBuyBuildHelpers::IsApartmentFixture(object, mAptSubLotToolsDisabled, mAptBaseLotToolsDisabled)) {
        movable = false;
    }
    return movable;
}

// 0x67b57e
bool cTSUserToolObject::CanPlaceAnother()
{
    Object *const object = ActiveObject();
    if (IsAspirationReward(As<cITSObject>(object)) || IsCareerReward(As<cITSObject>(object))) return false;
    return LeadObject(object)->GetAttributeTable()->GetFlags(kSoldOnceFlags) == 0;
}

// 0x67ef80
bool cTSUserToolObject::PlacesMore() { return mPlacesMore; }

// 0x67ef97
bool cTSUserToolObject::IsPlacedInSeries(uint32_t guid)
{
    ifaces::cITSObjectDefinition *const definition = objecttool::DefinitionOf(guid);
    return definition && definition->GetField(kInSeriesField) != 0;
}

// 0x67ef90
bool cTSUserToolObject::IsPlacingNew() { return mPlacingNew; }

// 0x67efba
bool cTSUserToolObject::IsRewardMode()
{
    cITSMainToolbar *const toolbar = Toolbar();
    return toolbar && toolbar->PanelMode() == cITSMainToolbar::kRewardMode;
}

// 0x67ad3a
int32_t cTSUserToolObject::GetCost() { return ActiveUndoable()->GetTotalCost(); }

// shared 0x300a0
void cTSUserToolObject::OnObjectCreated(cTSUserToolUndoableObject *) {}

// 0x67b508
bool cTSUserToolObject::IsFireplaceOrElevator(Object *object)
{
    if (ObjectPlacement::ObjectTraits::IsPlacementType76(object)) return true;
    int32_t first, second, kind;
    if (!objecttool::GetLinkData(object, &first, &second, &kind)) return false;
    if (kind == 2) { // `first` is the object it belongs to
        auto *const owner = static_cast<Object *>(DesignMode::ObjectById(static_cast<int16_t>(first)));
        if (!owner || !objecttool::GetLinkData(owner, &first, &second, &kind)) return false;
    }
    return kind == 1 || kind == 4;
}

// 0x67a8cc
void cTSUserToolObject::ChangeToFireplaceOrElevatorTool(Object *object)
{
    OnDeactivateTool();
    PostLeaveTool(ObjectPlacement::ObjectTraits::IsPlacementType76(object) ? kElevatorTool : kFireplaceTool);
}

// ---- steps the slots share ----

bool cTSUserToolObject::IsFreeOfApartmentRules(Object *object)
{
    return static_cast<cITSSimSystem *>(GetCachedSingletonC())->GetFlag41() && object->IsKind2Object();
}

Object *cTSUserToolObject::LeadObject(Object *object)
{
    PartRef tracker;
    if (!object->ForwardsPrimitives() || !object->QueryInterface(objectparts::kTrackerIid, tracker.AsPPVoid())) return object;
    return tracker->GetLeadHost()->GetMainObject();
}

bool cTSUserToolObject::IsDoorOrWindow(Object *object)
{
    const int32_t kind = object->ObjectKind();
    return kind == kWindowKind || kind == kDoorKind;
}

void cTSUserToolObject::PlayToolSound(uint32_t key)
{
    if (cIGZSndSys *const sounds = GetCachedSoundSystem()) sounds->PostEvent(1, key, 0, 0, 0);
}

void cTSUserToolObject::ShowFloorGrid(bool local, float scale)
{
    auto *const scene = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService());
    if (auto *const floors = static_cast<nTSSG::cIFloorManager *>(scene->GetFloorManager())) {
        floors->ShowGrid(true, local, scale);
    }
}

// ---- hook entry points ----

using Adapters = cTSUserToolObjectAdapters;
using Tool = cTSUserToolObject;

Tool *__fastcall Adapters::Construct(Self *self, void *) { return new (self) Self; }
void __fastcall Adapters::Destruct(Self *self, void *) { self->Tool::~Tool(); }
bool __fastcall Adapters::DoMessage(Self *self, void *, uint32_t message) { return self->Tool::UnidentifiedSlot3(message); }
bool __fastcall Adapters::Init(Self *self, void *, uint32_t guid) { return self->Tool::Init(guid); }
bool __fastcall Adapters::Shutdown(Self *self, void *) { return self->Tool::Shutdown(); }
uint32_t __fastcall Adapters::UnidentifiedSlot10(Self *self, void *, uint32_t message, uint32_t handled)
{
    return self->Tool::UnidentifiedSlot10(message, handled);
}
void __fastcall Adapters::UnidentifiedSlot11(Self *self, void *, uint32_t command) { self->Tool::UnidentifiedSlot11(command); }
uint32_t __fastcall Adapters::UnidentifiedSlot15(Self *self, void *) { return self->Tool::UnidentifiedSlot15(); }
bool __fastcall Adapters::PickFloorOrTerrain(Self *self, void *, int32_t x, int32_t y, float *outPoint, bool includeUnderground)
{
    return self->Tool::PickFloorOrTerrain(x, y, outPoint, includeUnderground);
}
bool __fastcall Adapters::PickFloorAtLevel(Self *self, void *, int32_t x, int32_t y, int32_t targetLevel, float *outPoint)
{
    return self->Tool::PickFloorAtLevel(x, y, targetLevel, outPoint);
}
void __fastcall Adapters::OnActivateTool(Self *self, void *) { self->Tool::OnActivateTool(); }
void __fastcall Adapters::OnButtonEvent(Self *self, void *, uint32_t eventType, const int32_t *pos)
{
    self->Tool::OnButtonEvent(eventType, pos);
}
void __fastcall Adapters::OnDeactivateTool(Self *self, void *) { self->Tool::OnDeactivateTool(); }
void __fastcall Adapters::UnidentifiedSlot50(Self *self, void *) { self->Tool::UnidentifiedSlot50(); }
void __fastcall Adapters::UnidentifiedSlot55(Self *self, void *, GroundCursorPos *pos) { self->Tool::UnidentifiedSlot55(pos); }
void __fastcall Adapters::UnidentifiedSlot56(Self *self, void *, GroundCursorPos *pos) { self->Tool::UnidentifiedSlot56(pos); }
void __fastcall Adapters::UnidentifiedSlot57(Self *self, void *, void *pos) { self->Tool::UnidentifiedSlot57(pos); }
bool __fastcall Adapters::StartListening(Self *self, void *) { return self->Tool::StartListening(); }
void __fastcall Adapters::CancelPlacement(Self *self, void *) { self->Tool::CancelPlacement(); }
bool __fastcall Adapters::CanPickUp(Self *self, void *, nTSSG::cIObject *model) { return self->Tool::CanPickUp(model); }
bool __fastcall Adapters::CanPlaceAnother(Self *self, void *) { return self->Tool::CanPlaceAnother(); }
bool __fastcall Adapters::IsPlacedInSeries(Self *self, void *, uint32_t guid) { return self->Tool::IsPlacedInSeries(guid); }
bool __fastcall Adapters::IsRewardMode(Self *self, void *) { return self->Tool::IsRewardMode(); }
int32_t __fastcall Adapters::GetCost(Self *self, void *) { return self->Tool::GetCost(); }
bool __fastcall Adapters::IsFireplaceOrElevator(Self *self, void *, Object *object)
{
    return self->Tool::IsFireplaceOrElevator(object);
}
void __fastcall Adapters::ChangeToFireplaceOrElevatorTool(Self *self, void *, Object *object)
{
    self->Tool::ChangeToFireplaceOrElevatorTool(object);
}
