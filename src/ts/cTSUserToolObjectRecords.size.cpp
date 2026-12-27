// cTSUserToolObject (src/ts/cTSUserToolObject.h): what it does to objects through its undo records: taking one in hand,
// making a new one, leaving it on the lot and selling it. Built for size, as the original is.
#include "ts/cTSUserToolObject.h"

#include "cas/cTSModelMaterialEntry.h"
#include "gz/cHitTrackPlayerServices.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cObject.h"
#include "ts/ObjectModelRef.h"
#include "ts/ObjectParts.h"
#include "ts/ObjectPlacementPermissions.h"
#include "ts/ObjectToolQueries.h"
#include "ts/OwnedObjects.h"
#include "ts/UndoRecords.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cITSCatalogProduct.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSUserToolPlopNeighborhoodObject.h" // ui_error
#include "ui/cTSWinSceneGraph.h"

using Object = ifaces::cTSObject;
using nTSWorld::WorldPoint;
using objectparts::PartRef;
using UndoableObject = cTSUserToolUndoableObject;

namespace {

constexpr uint32_t kFlagsAttribute = 8;
constexpr uint32_t kNotifiesOnUnplace = 0x4000;
constexpr uint32_t kFloorPatterns = 1; // of the catalogue's kinds of pattern

template <class T> void MakeIfMissing(cRZAutoRefCount<T> &undoable, cITSUserToolUndoManager *manager)
{
    if (!undoable) undorecords::Renew(undoable, manager);
}

WorldPoint PointOf(const GroundCursorPos &position) { return {position.x, position.y, position.level}; }

} // namespace

// ---- making the records and the object ----

// 0x67bf51
bool cTSUserToolObject::CreateUndoables()
{
    if (mHasDefinition) {
        mPlacesMore = IsPlacedInSeries(mObjectGuid);
        mDoorOrWindowType = static_cast<int16_t>(objecttool::DoorOrWindowTypeOf(mObjectGuid));
    }
    mEmptyPattern = mWorldDB->GetEmptyPatternName();
    auto *const floor = static_cast<cIPatternProduct *>(TSGlobals()->GetCatalog()->GetDefaultPattern(kFloorPatterns));
    if (floor) mDefaultPattern.text = floor->PatternName();

    MakeIfMissing(mUndoable, mUndoManager);
    MakeIfMissing(mLinkedUndoable, mUndoManager);
    MakeIfMissing(mFloorUndoable, mUndoManager);
    MakeIfMissing(mHeightUndoable, mUndoManager);
    MakeIfMissing(mWallUndoable, mUndoManager);
    MakeIfMissing(mFoundationUndoable, mUndoManager);
    MakeIfMissing(mStairsUndoable, mUndoManager);

    if (mHasDefinition) {
        CreateObjectToPlace();
        FaceCamera();
    }
    UpdateCursor();
    return true;
}

// 0x67fb6a
bool cTSUserToolObject::CreateObjectToPlace()
{
    const bool made = mHasDefinition && mUndoable && mUndoable->CreateObject(mObjectGuid);
    if (made) {
        if (Object *const object = mUndoable->mObject.Get()) {
            OnObjectCreated(mUndoable.Get());
            PrepareNewObject(object);
        }
        mPlacingNew = true;
        mReleasePlaces = true;
    }
    if (mHasLinkedDefinition && mLinkedUndoable && mLinkedUndoable->CreateObject(mLinkedObjectGuid)) {
        if (Object *const linked = mLinkedUndoable->mObject.Get()) PrepareNewObject(linked);
    }
    if (made && mUnidentifiedD6) objecttool::SetStateFlag80000OnParts(ActiveObject(), true);
    return made;
}

void cTSUserToolObject::PrepareNewObject(Object *object)
{
    ObjectModelRef model;
    if (model.Find(object)) {
        model->SetOption(kShownOption, false);
        ShowShapes(model.Get(), false);
    }
    ApplyMaterials(object);
}

void cTSUserToolObject::ApplyMaterials(Object *object)
{
    for (const auto &material : mMaterials) object->ApplyMaterialOverride(material.Get());
}

// ---- picking up ----

// 0x680ec5
bool cTSUserToolObject::PickUpObjectAt(int32_t x, int32_t y)
{
    float hit[3];
    nTSSG::cIObject *const model = PickObjectNear(x, y, hit, nullptr);
    if (!model) return false;
    Object *const object = model->GetOwner();
    if (!CanPickUp(model)) {
        if (!mSnapState.Reports().empty()) UserToolBuyBuildHelpers::ShowSnapErrors(this, &mSnapState, 1);
        return false;
    }

    mLinkedObjectActive = objecttool::HasNoLinkedObject(object);
    if (!ActiveUndoable()->PickUpObject(object)) return false;
    object->SetBeingPlaced(true);

    // Where the mouse holds it.
    const nGZSceneGraph::cRigidTransform transform = model->GetWorldTransform();
    const float *const ground = transform.Translation();
    int32_t groundOnScreen[2];
    mSceneGraphWin->WorldToScreen(groundOnScreen, ground);
    mGrabScreenX = groundOnScreen[0] - x;
    mGrabScreenY = groundOnScreen[1] - y;
    for (int axis = 0; axis < 3; ++axis) mGrabOffset[axis] = hit[axis] - ground[axis];
    object->GetDefinitionKey(&mPosition);

    mPlacingNew = false;
    SetCursor(kPlacingCursor);
    UserToolBuyBuildHelpers::EnableToolShortcuts(this, true);
    CreatePlacementIcons();
    const uint16_t placementType = object->GetAttribute(kPlacementTypeAttribute);
    if (placementType == kPirateShipType) PickUpStairsAndLandings(&mPosition);
    if (placementType == kFootprintRoomType) RemoveFootprintWalls(&mPosition);
    PlaceAt(&mPosition);
    UpdatePlacementIcons(&mPosition);
    SetPlacementValid(true);

    mMaterials.clear();
    for (uint32_t index = 0; index < object->GetMaterialOverrideCount(); ++index) {
        auto *const material = static_cast<cITSModelMaterialEntry *>(object->GetMaterialOverrideAt(index));
        mMaterials.push_back(cRZAutoRefCount<cITSModelMaterialEntry>(material));
    }

    // The other one of the pair, if it is one of a pair, costs nothing: it only changes places with this one.
    mPlacesMore = false;
    const uint32_t guid = object->GetObjectInfo()->GetLinkedInfo()->GetDataId();
    const auto makeOther = [this](UndoableObject *other, uint32_t otherGuid) {
        other->CreateObject(otherGuid);
        other->SetCost(0);
        ApplyMaterials(other->mObject.Get());
    };
    if (mLinkedObjectActive) {
        mLinkedObjectGuid = guid;
        mObjectGuid = objecttool::LinkedFromGuidOf(guid);
        mHasDefinition = objecttool::DefinitionOf(mObjectGuid) != nullptr;
        mHasLinkedDefinition = objecttool::DefinitionOf(mLinkedObjectGuid) != nullptr;
        if (mHasDefinition) makeOther(mUndoable.Get(), mObjectGuid);
    } else {
        SetObjectGuid(guid);
        if (mHasLinkedDefinition) makeOther(mLinkedUndoable.Get(), mLinkedObjectGuid);
    }

    PostObjectPickedUp(object);
    PlayToolSound(ts2_rva_10de5e4);
    return true;
}

// ---- leaving it on the lot ----

// 0x68033f
bool cTSUserToolObject::CommitPlacement()
{
    Object *const object = ActiveObject();
    if (!object) return false;
    RemoveAllTooltips();
    const int32_t cost = GetCost();

    WorldPoint position;
    object->GetDefinitionKey(&position);
    const bool mayStay = (!mAptSubLotToolsDisabled ||
                          placementrules::IsInListedRoom(object, &position.x, &mDisabledObjectIds, &mSnapState)) &&
                         placementrules::CanLeaveObject(object, nullptr);
    if (!mayStay && !IsFreeOfApartmentRules(object)) {
        if (!mSnapState.Reports().empty()) {
            UserToolBuyBuildHelpers::ShowSnapErrors(this, &mSnapState, 1);
            mPlacementFailed = true;
        }
        return false;
    }
    if (!IsUndoCostSuppressed() && !CanAfford(cost)) {
        PlayToolSound(ts2_rva_10de540);
        ShowErrorTooltip(false);
        return false;
    }

    if (mUnidentifiedD6) objecttool::SetStateFlag80000OnParts(ActiveObject(), false);
    if (object->GetAttribute(kPlacementTypeAttribute) == kPirateShipType && object->ForwardsPrimitives()) {
        GroundCursorPos ground;
        object->GetDefinitionKey(&ground);
        BuildStairsAndLandings(&ground);
    }
    RecordPlacement();
    if (mPlacingNew) mPlacementFailed = false;
    ClearPlacementIcons();
    mModel.Reset();
    return true;
}

// 0x67f661
void cTSUserToolObject::RecordPlacement()
{
    const cRZAutoRefCount<UndoableObject> placed(mLinkedObjectActive ? mLinkedUndoable : mUndoable);
    const cRZAutoRefCount<UndoableObject> other(mLinkedObjectActive ? mUndoable : mLinkedUndoable);
    UserToolBuyBuildHelpers::AddPostChild(placed.Get(), mStairsUndoable.Get());
    UserToolBuyBuildHelpers::AddPreChild(placed.Get(), mHeightUndoable.Get());
    UserToolBuyBuildHelpers::AddPreChild(placed.Get(), mFloorUndoable.Get());
    UserToolBuyBuildHelpers::AddPreChild(placed.Get(), mFoundationUndoable.Get());
    UserToolBuyBuildHelpers::AddPostChild(placed.Get(), mWallUndoable.Get());

    if (IsPlacingNew()) {
        WorldPoint position;
        placed->mObject->GetDefinitionKey(&position);
        objecttool::CreateOwnedObject(objecttool::kPlacementEffect, placed->mObject.Get(), &position);
    }
    if (mPlacingNew) {
        other->Commit();
        other->Shutdown();
    } else {
        // The other one of the pair was the one on the lot: its going belongs to the same step.
        const WorldPoint was = PointOf(other->GetPosition());
        const bool wasOnLot = mWorldDB->IsInWorldPoint(&was);
        if (wasOnLot) {
            ObjectModelRef model;
            if (model.Find(other->mObject.Get())) objecttool::SetModelValid(model.Get(), true);
        }
        other->DeleteObject();
        if (wasOnLot) {
            other->SetCost(0);
            UserToolBuyBuildHelpers::AddPostChild(placed.Get(), other.Get());
        } else {
            other->Shutdown();
        }
    }

    Object *const object = placed->mObject.Get();
    PushUndoable(placed.Get());
    object->SetBeingPlaced(false);
    undorecords::Renew(mUndoable, mUndoManager);
    undorecords::Renew(mLinkedUndoable, mUndoManager);
    undorecords::Renew(mFloorUndoable, mUndoManager);
    undorecords::Renew(mHeightUndoable, mUndoManager);
    undorecords::Renew(mWallUndoable, mUndoManager);
    undorecords::Renew(mFoundationUndoable, mUndoManager);
    undorecords::Renew(mStairsUndoable, mUndoManager);
}

// 0x67f659
void cTSUserToolObject::PushObjectUndoable(cITSUserToolUndoable *undoable) { PushUndoable(undoable); }

// ---- selling it ----

// 0x67fe65
bool cTSUserToolObject::DeleteHeldObject()
{
    RevertSurroundings();
    CommitFoundationUndoable();

    // Of a pair picked up from the lot, the one that stood there is sold, whichever is shown.
    bool sellsLinked = mLinkedObjectActive;
    if (!mPlacingNew) {
        const WorldPoint was = PointOf(mLinkedUndoable->GetPosition());
        sellsLinked = mWorldDB->IsInWorldPoint(&was);
    }
    const cRZAutoRefCount<UndoableObject> sold(sellsLinked ? mLinkedUndoable : mUndoable);
    const cRZAutoRefCount<UndoableObject> other(sellsLinked ? mUndoable : mLinkedUndoable);
    if (!mPlacingNew) {
        const WorldPoint was = PointOf(sold->GetPosition());
        objecttool::CreateOwnedObject(objecttool::kDeletionEffect, sold->mObject.Get(), &was);
    }

    bool notifies = false;
    if (Object *const object = sold->mObject.Get()) {
        ObjectModelRef model;
        if (model.Find(object)) objecttool::SetModelValid(model.Get(), true);
        if (object->ForwardsPrimitives()) {
            for (PartRef part = objectparts::LeadPart(object); part; part = part->GetNextHost()) {
                if (part->GetMainObject()->GetAttribute(kFlagsAttribute) & kNotifiesOnUnplace) notifies = true;
            }
        } else {
            notifies = object->NotifiesWorldOnUnplace();
        }
    }
    if (!sold->DeleteObject()) return false;

    if (notifies) ActiveUndoable()->PostWorldChangedMessage(kObjectChanged);
    PushObjectUndoable(sold.Get());
    if (mPlacingNew) {
        other->Commit();
    } else {
        other->DeleteObject();
    }
    other->Shutdown();
    undorecords::Renew(mUndoable, mUndoManager);
    undorecords::Renew(mLinkedUndoable, mUndoManager);
    SetCursor(mDefaultCursor);
    ClearPlacementIcons();
    UserToolBuyBuildHelpers::EnableToolShortcuts(this, false);
    mModel.Reset();
    mPlacesMore = false;
    return true;
}

// ---- hook entry points ----

using Adapters = cTSUserToolObjectAdapters;
using Tool = cTSUserToolObject;

bool __fastcall Adapters::CreateUndoables(Self *self, void *) { return self->Tool::CreateUndoables(); }
bool __fastcall Adapters::PickUpObjectAt(Self *self, void *, int32_t x, int32_t y) { return self->Tool::PickUpObjectAt(x, y); }
bool __fastcall Adapters::CreateObjectToPlace(Self *self, void *) { return self->Tool::CreateObjectToPlace(); }
bool __fastcall Adapters::DeleteHeldObject(Self *self, void *) { return self->Tool::DeleteHeldObject(); }
bool __fastcall Adapters::CommitPlacement(Self *self, void *) { return self->Tool::CommitPlacement(); }
void __fastcall Adapters::RecordPlacement(Self *self, void *) { self->Tool::RecordPlacement(); }
void __fastcall Adapters::PushObjectUndoable(Self *self, void *, cITSUserToolUndoable *undoable)
{
    self->Tool::PushObjectUndoable(undoable);
}
