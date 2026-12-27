// The object tool's record of one object (src/ts/cTSUserToolUndoableObject.h). Built for size, as the original is.
#include "ts/cTSUserToolUndoableObject.h"

#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/AttributeTable.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cTSObject.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "sg/SGUtilities.h"
#include "sg/cObject.h"
#include "sg/cRugManager.h"
#include "ts/ObjectModelRef.h"
#include "ts/ObjectParts.h"
#include "ts/TSNeighborhoodHelpers.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSFamily.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSSimSystem.h"
#include "ui/ObjectRewards.h"
#include "ui/RewardProducts.h"
#include "ui/cTSMainToolbar.h"
#include "world/ObjectPlacementRules.h"
#include "world/ObjectPlacementValidate.h"
#include "world/WorldMessageData.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/cWorldDB.h"

#include <new>

using Object = ifaces::cTSObject;
using nTSWorld::WorldPoint;
using nTSWorld::WorldTile;
using objectparts::PartRef;

namespace {

constexpr uint32_t kObjectDeletedMessage = 0x82; // data 1: the object's id
constexpr uint32_t kWorldChangedMessage = 0xeb425393;
constexpr uint32_t kObjectModelChanged = 6; // the world changed message's data 1
constexpr uint32_t kElevatorsChangedMessage = 0x90abebd5;
constexpr uint32_t kSupportAddedMessage = 0x6c7063af;
constexpr uint32_t kSupportRemovedMessage = 0x2c706877;

// Attributes of an object.
constexpr uint32_t kFlagsAttribute = 8;
constexpr uint32_t kElevatorAboveAttribute = 0x50;
constexpr uint32_t kElevatorBelowAttribute = 0x51;
constexpr uint32_t kPriceAttribute = 0x69;

constexpr uint32_t kHiddenForCutawayFlag = 0x400; // of kFlagsAttribute: hidden for the cutaway view; 0x6b6450 takes it off, 0x6b61bd puts it back
constexpr uint32_t kPriceField = 0x12; // of an object definition
constexpr int32_t kRugKind = 0x13;
constexpr int32_t kBusinessView = 2; // SeasonView: the lot is run as a business
constexpr uint32_t kNodeFlag2 = 2;   // of a scene node; the lighting manager gives objects that have it a data list of their own (cLightingManagerObjects.cpp)
constexpr uint32_t kUnknownIid = 1;   // cIGZUnknown

constexpr uint32_t kNotForSaleField = 0x3c; // of an object's attribute table
constexpr uint32_t kNotForSale = 1;
constexpr char kToggleSellBitTree[] = "Debug - Toggle Sell Bit";

constexpr uint32_t kElevatorLinkedEvent = 0x23;
constexpr int16_t kNoElevator = -1;

cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }
cITSSimSystem *SimSystem() { return static_cast<cITSSimSystem *>(GetCachedSingletonC()); }
cIGZMessageServer2 *MessageServer() { return As<cIGZMessageServer2>(GetCachedMessageServer()); }

cRZAutoRefCount<cRZMessage2Standard> NewMessage(uint32_t type)
{
    cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(type);
    return message;
}

// What the active family pays for something of the price.
int32_t FamilyPrice(int32_t price)
{
    auto *const state = As<cITSGameStateController>(TSGlobals()->GetGameStateController());
    auto *const family = state ? As<cITSFamily>(state->GetActiveFamily()) : nullptr;
    return family ? family->ScaleByLotModifiers(price) : price;
}

bool IsReward(Object *item)
{
    return IsAspirationReward(As<cITSObject>(item)) || IsCareerReward(As<cITSObject>(item));
}

// The reward is the Sim's to place: the career's token is used up, the aspiration points are spent.
void TakeReward(Object *item)
{
    auto *const reward = As<cITSObject>(item);
    if (IsCareerReward(reward)) MoveCareerRewardToken(reward, false);
    if (IsAspirationReward(reward)) SpendAspirationPoints(reward);
}

void GiveBackReward(Object *item)
{
    auto *const reward = As<cITSObject>(item);
    if (IsCareerReward(reward)) MoveCareerRewardToken(reward, true);
    if (IsAspirationReward(reward)) RefundAspirationPoints(reward);
}

bool IsRewardPanelOpen()
{
    cITSMainToolbar *const toolbar = Toolbar();
    return toolbar && toolbar->PanelMode() == cITSMainToolbar::kRewardMode;
}

WorldPoint PositionOf(Object *part)
{
    WorldPoint position;
    part->GetDefinitionKey(&position);
    return position;
}

Object *FindObject(ifaces::GscObjectTable *objects, int16_t id)
{
    return static_cast<Object *>(objects->FindObject(id));
}

} // namespace

// ---- the record ----

// 0x6b59aa
cTSUserToolUndoableObject::cTSUserToolUndoableObject()
    : mMode(kModeNone),
      mObjectGuid(0),
      mPosition{-1.0f, -1.0f, 0},
      mFacing(2),
      mContainerSlot(-1),
      mHeight(0.0f),
      mHadFlagBit(false), // DEVIATION(init): 0x6b59aa leaves it as the memory was; TakeFlagBit sets it before any use
      mWasOnLot(true),
      mDeletedByTool(false)
{
    ListenFor(kObjectDeletedMessage);
}

// 0x6b5a25
cTSUserToolUndoableObject::~cTSUserToolUndoableObject() noexcept {}

// 0x6b5c93
cTSUserToolUndoableObject *__cdecl cTSUserToolUndoableObject::Create()
{
    return new cTSUserToolUndoableObject;
}

// 0x6b5cc8
uint32_t __cdecl cTSUserToolUndoableObject::ClassId()
{
    return kClassId;
}

// 0x6b643a
void cTSUserToolUndoableObject::Shutdown()
{
    if (mMode == kModeDelete) DestroyObject();
    cTSUserToolUndoable::Shutdown();
}

// 0x6b5b9c
bool cTSUserToolUndoableObject::DoMessage(void *message)
{
    if (!message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (!As<cIGZUnknown>(message)->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid())) return false;
    if (standard->GetType() != kObjectDeletedMessage) return true;

    const auto deletedId = static_cast<int32_t>(standard->GetData1());
    if (mObject && deletedId == static_cast<int16_t>(mObject->GetObjectId())) {
        mObject = nullptr;
        mMode = kModeNone;
        mObjectGuid = 0;
        SetCost(0);
    }
    return true;
}

// 0x6b5aab
uint32_t cTSUserToolUndoableObject::DoSelf()
{
    if (!mObject) return 0;
    SetStateFlag1(mObject.Get(), false);
    PostModelChanged();
    RestoreFlagBit();
    if (mMode == kModeMove || mMode == kModeCreate) {
        PostSupportChange(true);
        objectundo::AnnounceRugAdded(mObject.Get());
    }
    objectundo::UpdateElevatorLinks(mObject.Get(), mMode);
    if (mMode == kModeCreate) objectundo::MarkForSale(mObject.Get());
    if (!mDeletedByTool && IsRewardPanelOpen()) {
        if (mMode == kModeCreate) TakeReward(mObject.Get());
        if (mMode == kModeDelete) GiveBackReward(mObject.Get());
    }
    return 0;
}

// 0x6b611e
uint32_t cTSUserToolUndoableObject::UndoSelf()
{
    Reverse(false);
    PostModelChanged();
    return 0;
}

// 0x6b611e: the same function as UndoSelf
uint32_t cTSUserToolUndoableObject::RedoSelf()
{
    return cTSUserToolUndoableObject::UndoSelf();
}

// 0x6b6168
uint32_t cTSUserToolUndoableObject::CommitSelf()
{
    SetStateFlag1(mObject.Get(), false);
    RestoreFlagBit();
    Reverse(true);
    if (mMode == kModeDelete) {
        cITSSimSystem *const simulation = SimSystem();
        if (simulation) simulation->PushB0();
        DestroyObject();
        if (simulation) simulation->PopB0();
    }
    mMode = kModeNone;
    mObjectGuid = 0;
    return 0;
}

// ---- for the tools ----

// 0x6b66e3
bool cTSUserToolUndoableObject::CreateObject(uint32_t guid)
{
    if (!MakeObject(guid)) return false;
    mObject->NotifyEvent12();
    mMode = kModeCreate;
    return true;
}

// 0x6b6878
bool cTSUserToolUndoableObject::PickUpObject(Object *object)
{
    if (!object) return false;
    object->NotifyEvent12();
    mObject = object;
    mObjectGuid = object->GetObjectInfo()->GetLinkedInfo()->GetDataId();
    RememberPlace(object);
    objectundo::AnnounceRugRemoved(object);
    PostSupportChange(false);
    SetStateFlag1(object, true);
    TakeFlagBit();
    mMode = kModeMove;
    return true;
}

// 0x6b6909
bool cTSUserToolUndoableObject::DeleteObject()
{
    if (!mObject) return false;
    TakeOffLot(mObject.Get());
    mDeletedByTool = true;
    if (mMode == kModeMove) {
        SetCost(IsReward(mObject.Get()) ? 0 : -mObject->GetScaledAttribute29Or69());
        mMode = kModeDelete;
    } else {
        DestroyObject();
        SetCost(0);
        mMode = kModeNone;
    }
    return true;
}

// 0x6b68ed
bool cTSUserToolUndoableObject::PlaceInSlot(Object *container, int16_t slot)
{
    if (!mObject) return false;
    PutInSlot(container, slot);
    return true;
}

// 0x6b6981
bool cTSUserToolUndoableObject::PlaceAt(const GroundCursorPos *position, float height)
{
    if (!mObject) return false;
    PutAt(position, height);
    return true;
}

// 0x6b6860
bool cTSUserToolUndoableObject::TurnObject(int32_t *facing)
{
    if (!mObject) return false;
    SetObjectFacing(facing);
    return true;
}

// 0x6b6016
void cTSUserToolUndoableObject::SetObjectFacing(int32_t *facing)
{
    if (mObject) mObject->SetFacingAndNotify(facing);
}

// ---- the steps of those ----

// 0x6b6710
bool cTSUserToolUndoableObject::MakeObject(uint32_t guid)
{
    cITSGlobals *const globals = TSGlobals();
    auto *const selector = static_cast<cITSObjectSelector *>(globals->GetObjectDefTable()->FindRecord(guid));
    const int32_t view = Toolbar()->SeasonView();
    if (!selector) return false;

    int32_t price = 0;
    if (!IsAspirationReward(selector) && !IsCareerReward(selector)) {
        price = static_cast<int32_t>(selector->GetDefinition()->GetField(kPriceField));
        if (view == kBusinessView) price = PriceForLotBusiness(price);
        price = FamilyPrice(price);
    }
    SetCost(price);

    ifaces::GscObjectTable *const objects = globals->GetObjectTable();
    cITSSimSystem *const simulation = SimSystem();
    if (simulation) simulation->PushB0();
    const int16_t id = objects->CreateObject(selector, 0, 0, 0);
    if (simulation) simulation->PopB0();
    Object *const object = FindObject(objects, id);
    if (!object) return false;

    mObject = object;
    mObjectGuid = guid;
    SetStateFlag1(object, true);
    TakeFlagBit();
    if (view == kBusinessView) mObject->SetAttribute(kPriceAttribute, price);
    objectundo::AnnounceRugRemoved(mObject.Get());
    return true;
}

// 0x6b5e91
void cTSUserToolUndoableObject::DestroyObject()
{
    if (!mObject) return;
    const uint32_t id = mObject->GetObjectId();
    mObject = nullptr;
    cITSGlobals *const globals = TSGlobals();
    ifaces::GscObjectTable *const objects = globals ? globals->GetObjectTable() : nullptr;
    if (objects) objects->DeleteObject(id);
}

// 0x6b6481
void cTSUserToolUndoableObject::Reverse(bool committing)
{
    switch (mMode) {
    case kModeCreate:
        if (!committing) {
            PostSupportChange(false);
            objectundo::AnnounceRugRemoved(mObject.Get());
        }
        RememberPlace(mObject.Get());
        if (!committing) {
            if (!mDeletedByTool && IsRewardPanelOpen()) GiveBackReward(mObject.Get());
            objectundo::UpdateElevatorLinks(mObject.Get(), kModeDelete);
        }
        TakeOffLot(mObject.Get());
        mMode = kModeDelete;
        break;

    case kModeDelete:
        if (!mWasOnLot) {
            mObject->RemoveFromContainerSlot(1, 0);
        } else {
            if (mContainer) {
                PutInSlot(mContainer.Get(), mContainerSlot);
            } else {
                SetObjectFacing(&mFacing);
                PutAt(&mPosition, mHeight);
            }
            PostSupportChange(true);
        }
        if (!committing) {
            objectundo::AnnounceRugAdded(mObject.Get());
            if (!mDeletedByTool && IsRewardPanelOpen()) TakeReward(mObject.Get());
            objectundo::UpdateElevatorLinks(mObject.Get(), kModeCreate);
        }
        mMode = kModeCreate;
        break;

    case kModeMove: {
        if (!committing) {
            PostSupportChange(false);
            objectundo::AnnounceRugRemoved(mObject.Get());
        }
        const bool wasOnLot = mWasOnLot;
        // DEVIATION(ub-fix): 0x6b6481 keeps the old container uncounted while RememberPlace lets go of it.
        const cRZAutoRefCount<Object> container = mContainer;
        const int16_t slot = mContainerSlot;
        const GroundCursorPos position = mPosition;
        int32_t facing = mFacing;
        const float height = mHeight;
        RememberPlace(mObject.Get());
        if (!wasOnLot) {
            mObject->RemoveFromContainerSlot(1, 0);
        } else {
            if (container) {
                PutInSlot(container.Get(), slot);
            } else {
                SetObjectFacing(&facing);
                PutAt(&position, height);
            }
            PostSupportChange(true);
            objectundo::AnnounceRugAdded(mObject.Get());
        }
        if (!committing) objectundo::UpdateElevatorLinks(mObject.Get(), kModeMove);
        break;
    }
    }
}

// 0x6b6097
void cTSUserToolUndoableObject::RememberPlace(Object *object)
{
    mWasOnLot = object->IsAvailable() != 0;
    if (!mWasOnLot) return;
    mContainer = object->GetLinkedObject();
    if (mContainer) {
        mContainerSlot = object->GetContainerSlot();
    } else {
        GroundCursorPos position;
        mPosition = *static_cast<const GroundCursorPos *>(object->GetDefinitionKey(&position));
        mFacing = object->GetFacingNotch();
    }
    mHeight = object->GetStandingHeight();
}

// 0x6b6040
void cTSUserToolUndoableObject::PutInSlot(Object *container, int16_t slot)
{
    if (!mObject || !container || slot < 0) return;
    if (mObject->IsAvailable()) mObject->RemoveFromContainerSlot(0, 0);
    mObject->PlaceInContainerSlot(container, slot);
}

// 0x6b61e9
void cTSUserToolUndoableObject::PutAt(const GroundCursorPos *position, float height)
{
    if (!mObject) return;
    if (mObject->IsAvailable()) mObject->RemoveFromContainerSlot(0, 0);
    mObject->NoteWorldPosition(&position->x, height);
}

// 0x6b6450
void cTSUserToolUndoableObject::TakeFlagBit()
{
    if (!mObject) return;
    const uint32_t flags = mObject->GetAttribute(kFlagsAttribute);
    mHadFlagBit = (flags & kHiddenForCutawayFlag) != 0;
    mObject->SetAttribute(kFlagsAttribute, flags & ~kHiddenForCutawayFlag);
}

// 0x6b61bd
void cTSUserToolUndoableObject::RestoreFlagBit()
{
    if (mHadFlagBit && mObject) {
        mObject->SetAttribute(kFlagsAttribute, mObject->GetAttribute(kFlagsAttribute) | kHiddenForCutawayFlag);
    }
}

// 0x6b69a5
void cTSUserToolUndoableObject::PostModelChanged()
{
    if (!mObject) return;
    ObjectModelRef model;
    if (!model.Find(mObject.Get()) || !nGZSceneGraph::SubtreeHasFlag(model.Get(), kNodeFlag2)) return;
    const auto message = NewMessage(kWorldChangedMessage);
    message->SetData1(kObjectModelChanged);
    message->SetIGZUnknown(objectundo::ModelInterface(model.Get(), kUnknownIid, nullptr).Get());
    MessageServer()->MessagePost(message.Get(), false);
}

// 0x6b6dc7
void cTSUserToolUndoableObject::PostSupportChange(bool added)
{
    if (!mObject) return;
    const auto post = [this, added](Object *part) {
        if (!part->IsKind5Object()) return;
        const WorldPoint position = PositionOf(part);
        PostSupportChangeAt(&position, added);
    };
    if (!mObject->ForwardsPrimitives()) {
        post(mObject.Get());
        return;
    }
    for (PartRef part = objectparts::LeadPart(mObject.Get()); part; part = part->GetNextHost()) post(part->GetMainObject());
}

// 0x6b6ea0
void cTSUserToolUndoableObject::PostSupportChangeAt(const WorldPoint *position, bool added)
{
    if (position->level == mWorldDB->GetMaxLevel()) return;
    const auto message = NewMessage(added ? kSupportAddedMessage : kSupportRemovedMessage);
    WorldTile tile;
    worldmath::PositionToTileQuadrant(reinterpret_cast<worldmath::TileQuadrant *>(&tile), &position->x);
    ++tile.level;
    tile.segments = nTSWorld::cSupportChanged::kAllSegments;
    const int32_t objectId = added ? -1 : static_cast<int16_t>(mObject->GetObjectId());
    const cRZAutoRefCount<nTSWorld::cSupportChanged> change(
        new nTSWorld::cSupportChanged(added, nTSWorld::cSupportChanged::kObject, &tile, objectId));
    message->SetIGZUnknown(change.Get());
    MessageServer()->MessageSend(message.Get());
}

// 0x6b5dbb
void __stdcall cTSUserToolUndoableObject::SetStateFlag1(Object *object, bool on)
{
    if (!object) return;
    // ORIGINAL-BUG: taking the flag away ors the inverted mask in instead of masking with it, so the flag stays on and
    // the other low flags all come on too. (0x6b5dbb)
    const uint32_t bits = on ? 1u : ~1u;
    const auto setFlags = [bits](Object *part) {
        As<cITSObject>(part)->SetLowStateFlags(part->GetLowStateFlags() | bits);
    };
    if (!object->ForwardsPrimitives()) {
        setFlags(object);
        return;
    }
    for (PartRef part = objectparts::LeadPart(object); part; part = part->GetNextHost()) setFlags(part->GetMainObject());
}

// 0x6b613b
void __stdcall cTSUserToolUndoableObject::TakeOffLot(Object *object)
{
    if (!object) return;
    SetStateFlag1(object, false);
    object->RemoveFromContainerSlot(1, 0);
    object->NotifyEvent50();
}

// ---- the steps that need no record ----

namespace objectundo {

namespace {

void SendRugMessage(uint32_t type, Object *rug)
{
    const auto message = NewMessage(type);
    message->SetVoid1(rug);
    MessageServer()->MessageSend(message.Get());
}

uint16_t LeadId(ifaces::ObjectTrackerHost *lead) { return lead->GetMainObject()->GetObjectId(); }

// The tile a part stands on when the lead part stands at `lead`.
WorldTile TileOfPart(const WorldPoint &lead, ifaces::ObjectTrackerHost *part, int32_t facing)
{
    WorldPoint offset;
    ObjectPlacement::PartOffsetFromLead(&offset.x, part, &facing);
    const WorldPoint position{lead.x + offset.x, lead.y + offset.y, lead.level + offset.level};
    WorldTile tile{};
    worldmath::PositionToTile(&tile.x, &position.x);
    return tile;
}

} // namespace

// 0x6b634d
void __cdecl AnnounceRugAdded(Object *item)
{
    if (!item || item->ObjectKind() != kRugKind) return;
    ObjectModelRef model;
    if (!model.Find(item)) return;
    model->SetTreeHidden(1, 0); // the rug manager draws it from here on
    SendRugMessage(nTSSG::cRugManager::kRugAddedMessage, item);
}

// 0x6b5cce
void __cdecl AnnounceRugRemoved(Object *item)
{
    if (!item || item->ObjectKind() != kRugKind) return;
    ObjectModelRef model;
    if (!model.Find(item)) return;
    SendRugMessage(nTSSG::cRugManager::kRugRemovedMessage, item);
    model->SetTreeHidden(0, 1);
}

// 0x6b622d
void __cdecl MarkForSale(Object *item)
{
    cITSMainToolbar *const toolbar = Toolbar();
    if (toolbar->SeasonView() != kBusinessView) return;

    PartRef tracker;
    if (item->QueryInterface(objectparts::kTrackerIid, tracker.AsPPVoid())) {
        if (ifaces::ObjectTrackerHost *const lead = tracker->GetLeadHost()) item = lead->GetMainObject();
    }
    ifaces::AttributeTable *const attributes = item->GetAttributeTable();
    if (attributes && (attributes->GetMarginAttribute(kNotForSaleField) & kNotForSale)) return;

    const auto zoom = static_cast<uint16_t>(toolbar->Zoom());
    const int32_t price = FamilyPrice(WholesalePrice(item->GetDefinitionField12()));
    uint16_t arguments[4] = {zoom, static_cast<uint16_t>(price), 0, 0};
    const uint16_t id = item->GetObjectId();
    item->RunTreeByName(item->GetTreeOwner(), id, const_cast<char *>(kToggleSellBitTree), arguments, 0, 0, 0);
}

// 0x6b6abc
void __cdecl UpdateElevatorLinks(Object *part, uint32_t mode)
{
    if (!ObjectPlacement::ObjectTraits::IsPlacementType76(part)) return;
    MessageServer()->MessagePost(NewMessage(kElevatorsChangedMessage).Get(), false);

    nTSWorld::cIWorldDB *const world = worldsvc::GetWorldDB();
    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();
    const int32_t facing = part->GetFacingNotch();
    const WorldPoint position = PositionOf(part);
    PartRef tracker;
    if (!part->QueryInterface(objectparts::kTrackerIid, tracker.AsPPVoid())) return;
    ifaces::ObjectTrackerHost *const lead = tracker->GetLeadHost();
    const uint16_t leadId = LeadId(lead);
    WorldPoint offset;
    ObjectPlacement::PartOffsetFromLead(&offset.x, tracker.Get(), &facing);
    const WorldPoint leadPosition{position.x - offset.x, position.y - offset.y, position.level - offset.level};

    ifaces::ObjectTrackerHost *car = lead; // the part that takes up a tile
    while (car && !worldobjects::HasTileCorners(car->GetMainObject())) car = car->GetNextHost();
    if (!car) return;
    const WorldTile tile = TileOfPart(leadPosition, car, facing);

    // The neighbours it had close up without it.
    const auto oldAboveId = static_cast<int16_t>(lead->GetMainObject()->GetAttribute(kElevatorAboveAttribute));
    const auto oldBelowId = static_cast<int16_t>(lead->GetMainObject()->GetAttribute(kElevatorBelowAttribute));
    Object *const oldAbove = FindObject(objects, oldAboveId);
    Object *const oldBelow = FindObject(objects, oldBelowId);
    if (mode != cTSUserToolUndoableObject::kModeCreate) {
        if (oldAbove) SetElevatorLinks(oldAbove, kNoElevator, oldAbove->GetAttribute(kElevatorAboveAttribute));
        if (oldBelow) SetElevatorLinks(oldBelow, oldBelow->GetAttribute(kElevatorBelowAttribute), kNoElevator);
        if (mode == cTSUserToolUndoableObject::kModeDelete) return;
    }

    int16_t aboveId;
    int16_t belowId;
    FindElevatorNeighbours(&tile, &aboveId, &belowId, world);
    SetElevatorLinks(lead->GetMainObject(), belowId, aboveId);
    Object *const above = FindObject(objects, aboveId);
    Object *const below = FindObject(objects, belowId);
    if (above) SetElevatorLinks(above, leadId, above->GetAttribute(kElevatorAboveAttribute));
    if (below) SetElevatorLinks(below, below->GetAttribute(kElevatorBelowAttribute), leadId);
}

// 0x6b5fab
void __cdecl SetElevatorLinks(Object *elevator, int32_t below, int32_t above)
{
    elevator->SetAttribute(kElevatorBelowAttribute, below);
    elevator->SetAttribute(kElevatorAboveAttribute, above);
    elevator->SetArgument(0, below);
    elevator->SetArgument(1, above);
    uint16_t arguments[4] = {static_cast<uint16_t>(below), static_cast<uint16_t>(above), 0, 0};
    elevator->NotifyObjectEvent(kElevatorLinkedEvent, elevator->GetObjectId(), arguments, 0, 0);
}

// 0x6b5c3f
void __cdecl FindElevatorNeighbours(const WorldTile *tile, int16_t *above, int16_t *below, nTSWorld::cIWorldDB *world)
{
    const WorldTile tileAbove{tile->x, tile->y, tile->level + 1};
    const WorldTile tileBelow{tile->x, tile->y, tile->level - 1};
    *above = ElevatorOnTile(&tileAbove, world);
    *below = ElevatorOnTile(&tileBelow, world);
}

// 0x6b5ecf
int16_t __cdecl ElevatorOnTile(const WorldTile *tile, nTSWorld::cIWorldDB *world)
{
    if (!world->IsInterior(tile)) return kNoElevator;
    const int32_t count = world->CountObjects(tile);
    for (int32_t index = 0; index < count; ++index) {
        auto *const object = static_cast<Object *>(worldobjects::TileObject(index, tile, 1));
        if (!object || !worldobjects::HasTileCorners(object)) continue;
        PartRef tracker;
        if (!object->QueryInterface(objectparts::kTrackerIid, tracker.AsPPVoid())) continue;
        return static_cast<int16_t>(LeadId(tracker->GetLeadHost()));
    }
    return kNoElevator;
}

// 0x6b5920
cRZAutoRefCount<cIGZUnknown> __cdecl ModelInterface(nTSSG::cIObject *model, uint32_t iid, void *)
{
    cRZAutoRefCount<cIGZUnknown> found;
    static_cast<cIEdithObjectAggregate *>(model)->QueryInterface(iid, found.AsPPVoid());
    return found;
}

} // namespace objectundo

// ---- hook entry points ----

cTSUserToolUndoableObject *__fastcall cTSUserToolUndoableObjectAdapters::Construct(Self *self, void *)
{
    return new (self) Self;
}

void __fastcall cTSUserToolUndoableObjectAdapters::Destruct(Self *self, void *)
{
    self->Self::~Self();
}

cTSUserToolUndoableObject *__fastcall cTSUserToolUndoableObjectAdapters::DeletingDestructor(Self *self, void *,
                                                                                             uint32_t flags)
{
    self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

void __fastcall cTSUserToolUndoableObjectAdapters::Shutdown(Self *self, void *)
{
    self->Self::Shutdown();
}

uint32_t __fastcall cTSUserToolUndoableObjectAdapters::DoSelf(Self *self, void *)
{
    return self->Self::DoSelf();
}

uint32_t __fastcall cTSUserToolUndoableObjectAdapters::UndoSelf(Self *self, void *)
{
    return self->Self::UndoSelf();
}

uint32_t __fastcall cTSUserToolUndoableObjectAdapters::CommitSelf(Self *self, void *)
{
    return self->Self::CommitSelf();
}

bool __fastcall cTSUserToolUndoableObjectAdapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<Self *>(face)->Self::DoMessage(message);
}
