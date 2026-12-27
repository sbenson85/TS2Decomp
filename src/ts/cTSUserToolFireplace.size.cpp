// The fireplace tool (src/ts/cTSUserToolFireplace.h). Built for size, as the original is.
#include "ts/cTSUserToolFireplace.h"

#include "cas/cTSModelMaterialEntry.h"
#include "compgeom/CompGeom.h"
#include "gz/cGZMessageServer2.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cIGZVariant.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSObjectSlot.h"
#include "ifaces/cTSObject.h"
#include "rz/RZMessageServer.h"
#include "rz/cRZMessage2Standard.h"
#include "sg/DesignMode.h"
#include "sg/cObject.h"
#include "ts/ObjectModelRef.h"
#include "ts/ObjectParts.h"
#include "ts/ObjectPlacementPermissions.h"
#include "ts/ObjectToolQueries.h"
#include "ts/UndoRecords.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSProductBuildStructures.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSUserToolElevator.h" // PostObjectToolChosen
#include "world/ObjectPlacementRules.h"
#include "world/WorldHeights.h"
#include "world/WorldLotQueries.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/WorldTileRects.h"
#include "world/cPartitionManager.h"
#include "world/cWorldRoof.h"

#include <algorithm>
#include <cmath>
#include <string.h> // _stricmp
#include <vector>

using Object = ifaces::cTSObject;
using RecordRef = cRZAutoRefCount<cTSUserToolUndoableObject>;
using nGZCompGeom::NearlyEqual;
using nTSWorld::cIWorldDB;
using nTSWorld::cIWorldRoof;
using nTSWorld::WorldPoint;
using nTSWorld::WorldTile;
using objectparts::LeadPart;
using objectparts::PartRef;
using ObjectPlacement::ObjectTraits;
using ObjectPlacement::TileEdgeSegmentSet;
using worldstructure::WallSegment;

namespace {

constexpr uint32_t kFireplacePickedUpMessage = 0xac76f61e; // data 1: the object's id
constexpr uint32_t kLinkedEvent = 0x23;                    // of an object; its arguments: what is under it and over it

constexpr uint32_t kPriceAttribute = 0x29;  // of an object: what was paid for it
constexpr uint32_t kLetsChimneyThrough = 1; // a flag of kPlacementAttribute

constexpr int8_t kWholeTile = 0xf;
constexpr int kTileSides = 4;
constexpr float kLeastTopHeight = 2.0f; // the top parts reach at least that high
constexpr float kHeightOverRoof = 2.0f; // and that much over the roof
constexpr float kHalfNotchAngle = 3.1415927f * 0.125f; // half an eighth of a turn, for a quaternion

int32_t IdOf(Object *part) { return static_cast<int16_t>(part->GetObjectId()); }
Object *ObjectOf(int32_t id) { return static_cast<Object *>(DesignMode::ObjectById(static_cast<int16_t>(id))); }

WorldPoint PointOf(const GroundCursorPos &position) { return {position.x, position.y, position.level}; }

GroundCursorPos PositionOf(Object *placed)
{
    GroundCursorPos position;
    placed->GetDefinitionKey(&position);
    return position;
}

// Where the object's chimney is, or would be.
GroundCursorPos ChimneyPosition(Object *fireplace)
{
    int32_t x, y;
    cTSUserToolFireplace::ChimneyStep(fireplace, &x, &y);
    GroundCursorPos position = PositionOf(fireplace);
    position.x += static_cast<float>(x);
    position.y += static_cast<float>(y);
    return position;
}

WorldTile TileOf(const GroundCursorPos &position)
{
    WorldTile tile{};
    worldmath::PositionToTile(&tile.x, &position.x);
    return tile;
}

// The kind of part the object is; 0 (none) for null and for an object that does not link. `below` is what it has under it.
int32_t PartKindOf(Object *part, int32_t *below)
{
    int32_t above;
    int32_t kind;
    return part && objecttool::GetLinkData(part, below, &above, &kind) ? kind : 0;
}

bool IsOfKind(Object *part, cTSUserToolFireplace::PartKind kind)
{
    int32_t below;
    return PartKindOf(part, &below) == kind;
}

// The guid of the object definition with the name; `guid` stays when there is none.
void FindGuid(const char *name, uint32_t *guid)
{
    auto *const definition =
        static_cast<ifaces::cITSObjectSelector *>(TSGlobals()->GetObjectDefTable()->SelectByName(name));
    if (definition) *guid = definition->GetGUID();
}

void FindGuids(cITSProductFireplace *product, cTSUserToolFireplace::ChimneyGuids *guids)
{
    FindGuid(product->GetChimneyHearthObjectName(), &guids->segment);
    FindGuid(product->GetChimneyTopObjectName(), &guids->top);
    FindGuid(product->GetChimneyTopFPObjectName(), &guids->topFP);
    FindGuid(product->GetChimneyFoundationObjectName(), &guids->foundation);
}

void CommitAll(cTSUserToolFireplace::Records *records)
{
    for (const RecordRef &record : *records) {
        record->Commit();
        record->Shutdown();
    }
    records->clear();
}

int32_t CostOf(const cTSUserToolFireplace::Records &records)
{
    int32_t cost = 0;
    for (const RecordRef &record : records) cost += record->GetTotalCost();
    return cost;
}

// A chimney may go through all the tiles the part stands on.
bool AreTilesClear(Object *chimneyPart)
{
    if (!chimneyPart->ForwardsPrimitives()) {
        const WorldTile tile = TileOf(PositionOf(chimneyPart));
        return cTSUserToolFireplace::IsClearTile(&tile);
    }
    for (PartRef part = LeadPart(chimneyPart); part; part = part->GetNextHost()) {
        const WorldTile tile = TileOf(PositionOf(part->GetMainObject()));
        if (!cTSUserToolFireplace::IsClearTile(&tile)) return false;
    }
    return true;
}

} // namespace

// An object of the lot, to be made again.
struct cTSUserToolFireplace::SavedObject {
    // What stands in its slots is taken away; the records go to `removed`.
    SavedObject(cTSUserToolFireplace *tool, Object *object, Records *removed)
        : guid(object->GetObjectInfo()->GetLinkedInfo()->GetDataId()), position(PositionOf(object)),
          facing(object->GetFacingNotch()), height(object->GetStandingHeight())
    {
        const uint32_t count = object->GetMaterialOverrideCount();
        for (uint32_t index = 0; index < count; ++index) {
            materials.emplace_back(static_cast<cITSModelMaterialEntry *>(object->GetMaterialOverrideAt(index)));
        }
        tool->RemoveSlotObjects(object, removed, &contents);
    }

    void ApplyMaterials(Object *made) const
    {
        for (const auto &material : materials) made->ApplyMaterialOverride(material.Get());
    }

    uint32_t guid;
    GroundCursorPos position;
    int32_t facing;
    float height;
    std::vector<cRZAutoRefCount<cITSModelMaterialEntry>> materials;
    SlotContents contents;
};

// Where a chimney goes up.
struct cTSUserToolFireplace::ChimneySite {
    GroundCursorPos At(int32_t onLevel) const { return {x, y, onLevel}; }

    // From the ground of the top level to that of the next.
    float HeightToNextLevel() const
    {
        const WorldPoint here{x, y, top};
        const WorldPoint over{x, y, top + 1};
        const auto ground = static_cast<float>(worldheights::GroundHeightAt(&over));
        return static_cast<float>(ground - worldheights::GroundHeightAt(&here));
    }
    // With no roof to go through, a chimney needs a wall's height there.
    bool IsTooLow() const { return top <= level && worldsvc::GetWorldDB()->GetWallHeight() > HeightToNextLevel(); }

    float x, y;
    int32_t level; // the fireplace's
    int32_t top;   // the highest level up to which there is a building or a roof on each
    int32_t facing;
};

// 0x69b86e
cTSUserToolFireplace::cTSUserToolFireplace() : mPickedObjectId(kNoObject), mRefusal(kNotRefused) {}

// 0x69b949
cTSUserToolFireplace::~cTSUserToolFireplace() noexcept = default;

// 0x69d44c
cIGZUnknown *__cdecl cTSUserToolFireplace::Create() { return new cTSUserToolFireplace; }

// 0x69d900
bool cTSUserToolFireplace::Init(uint32_t guid)
{
    StartListening();
    if (guid) {
        const uint32_t key = *reinterpret_cast<ifaces::cIGZVariant *>(guid)->AsUint32Ref();
        auto *const product = static_cast<cITSProductFireplace *>(TSGlobals()->GetCatalog()->FindFireplace(key));
        auto *const mantle = static_cast<ifaces::cITSObjectSelector *>(
            TSGlobals()->GetObjectDefTable()->SelectByName(product->GetMantleObjectName()));
        if (mantle) SetObjectGuid(mantle->GetGUID());
        FindGuids(product, &mGuids);
    }
    CreateUndoables();
    return true;
}

// 0x69e896
bool cTSUserToolFireplace::Shutdown()
{
    CommitAll(&mPlacedParts);
    CommitAll(&mRemovedParts);
    CommitAll(&mRebuiltParts);
    CommitAll(&mReplacedParts);
    return cTSUserToolObject::Shutdown();
}

// 0x69d481
uint32_t cTSUserToolFireplace::UnidentifiedSlot15() { return kClassId; }

// 0x69b9df
void cTSUserToolFireplace::UnidentifiedSlot50()
{
    cTSUserToolObject::UnidentifiedSlot50();
    cTSUserToolElevator::PostObjectToolChosen();
}

// ---- the mouse ----

// 0x69e25f
void cTSUserToolFireplace::UnidentifiedSlot57(void *pos)
{
    if (mPlacedParts.empty()) { // no chimney of its own: it goes in front of one
        Object *const object = ActiveObject();
        if (!object || !mUndoable) return;
        int32_t chimney;
        if (IsColumn(object) || !FindChimney(object, &chimney)) {
            if (mReleasePlaces) ShowErrors();
            return;
        }
        if (!FitsBetweenWalls(mUndoable->mObject.Get())) {
            mRefusal = kWallInTheWay;
            ShowErrors();
            return;
        }
        if (!CanAfford(GetCost())) {
            ShowErrorTooltip(false);
            return;
        }
        Chain chain;
        ListChain(ObjectOf(chimney), &chain);
        InsertIntoChain(&chain, &mPlacedParts, chimney, static_cast<const GroundCursorPos *>(pos));
    }
    ShowErrors();
    cTSUserToolObject::UnidentifiedSlot57(pos);
}

// 0x69e23f
void cTSUserToolFireplace::UnidentifiedSlot58(GroundCursorPos *pos)
{
    if (IsTurnedByDrag()) cTSUserToolObject::UnidentifiedSlot58(pos);
}

// ---- picking up and putting down ----

// 0x69d813
bool cTSUserToolFireplace::CanPickUp(nTSSG::cIObject *model)
{
    Object *object = model->GetOwner();
    if (!object) return false;
    mErrors.Reset();
    if (mAptToolsDisabled) return false;

    int32_t below, above, kind;
    if (!objecttool::GetLinkData(object, &below, &above, &kind)) return false;
    mPickedObjectId = IdOf(object);
    if (kind == kChimney) {
        object = ObjectOf(below);
        if (!object) return false;
        mPickedObjectId = IdOf(object);
        if (!objecttool::GetLinkData(object, &below, &above, &kind)) return false;
    }
    return (kind == kFireplace || kind == kColumn) && placementrules::CanDeleteObject(object, &mErrors);
}

// 0x69ee8d
bool cTSUserToolFireplace::PickUpObjectAt(int32_t x, int32_t y)
{
    float hit[3];
    nTSSG::cIObject *const model = PickObjectNear(x, y, hit, nullptr);
    if (!model) return false;
    if (!CanPickUp(model)) {
        ShowErrors();
        return false;
    }
    Object *const object = ObjectOf(mPickedObjectId);
    mPickedObjectId = kNoObject;
    mRemovedParts.clear();
    if (!object) return false;

    Chain chain;
    ListChain(object, &chain);
    const SavedObject saved(this, object, &mRemovedParts);
    GroundCursorPos position = saved.position;

    const uint32_t oldGuid = mObjectGuid;
    SetObjectGuid(saved.guid);
    ChimneyGuids guids{};
    FindChimneyGuids(object->GetObjectInfo()->GetLinkedInfo()->GetCatalogName(), &guids);
    if (guids.segment && guids.top) mGuids = guids;

    if (IsWholeChain(&chain)) {
        RemoveChain(&chain);
    } else {
        // UNKNOWN: why 0x69ee8d puts the new fireplace where the chimney was; the next move of the cursor takes it from there.
        position = ChimneyPosition(object);
        RebuildRest(&chain, &mRebuiltParts, IdOf(object));
    }

    // What the mouse holds is a new fireplace, for the price of the old.
    const uint16_t price = object->GetAttribute(kPriceAttribute);
    if (mUndoable) {
        mUndoable->Commit();
        mUndoable->Shutdown();
        undorecords::Renew(mUndoable, mUndoManager);
    }
    if (!CreateObjectToPlace() || !mUndoable || !ActiveObject()) {
        SetObjectGuid(oldGuid);
        return false;
    }
    int32_t facing = saved.facing;
    mUndoable->TurnObject(&facing);
    mUndoable->PlaceAt(&position, 0.0f);
    Object *const placed = ActiveObject();
    placed->SetAttribute(kPriceAttribute, price);
    mUndoable->SetCost(static_cast<int16_t>(price));
    ObjectModelRef placedModel;
    if (placedModel.Find(placed)) placedModel->SetOption(kShownOption, true);
    saved.ApplyMaterials(placed);
    if (!saved.contents.empty()) PutBackSlotObjects(mUndoable.Get(), &saved.contents);

    mPlacesMore = false;
    CreatePlacementIcons();
    SetCursor(kPlacingCursor);
    PostPickedUp(placed);
    UserToolBuyBuildHelpers::EnableToolShortcuts(this, true);
    return true;
}

// 0x69f2fc
bool cTSUserToolFireplace::PlaceAt(const GroundCursorPos *position)
{
    mRefusal = kNotRefused;
    mErrors.Reset();
    ClearPlaced();
    if (!cTSUserToolObject::PlaceAt(position)) {
        GroundCursorPos snapped;
        SnapPosition(&snapped, position);
        placementrules::CanMoveObjectTo(ActiveObject(), &snapped.x, 0.0f, &mErrors); // for the reasons
        return false;
    }
    Object *const fireplace = ActiveObject();
    if (!FitsBetweenWalls(fireplace)) {
        mRefusal = kWallInTheWay;
        return false;
    }
    if (fireplace->ForwardsPrimitives() && HasChimneyBehind(fireplace)) {
        int32_t chimney;
        if (FindChimney(fireplace, &chimney)) return true;
        mRefusal = kDoesNotFitChimney;
        return false;
    }
    if (!PutUpChimney(fireplace, position)) {
        ClearPlaced();
        return false;
    }
    TellLinks(false);
    return true;
}

// 0x69f2e5
bool cTSUserToolFireplace::RotateTo(const int32_t *facing)
{
    ClearPlaced();
    return cTSUserToolObject::RotateTo(facing);
}

// 0x69fdb1
bool cTSUserToolFireplace::RotateBy(int32_t notches)
{
    ClearPlaced();
    return cTSUserToolObject::RotateBy(notches);
}

// 0x69e9fb
GroundCursorPos *cTSUserToolFireplace::SnapPosition(GroundCursorPos *out, const GroundCursorPos *in)
{
    return cTSUserToolObject::SnapPosition(out, in);
}

// 0x69e65d
void cTSUserToolFireplace::CancelPlacement()
{
    PutBackTaken();
    ClearPlaced();
    cTSUserToolObject::CancelPlacement();
}

// 0x69ecf6
bool cTSUserToolFireplace::DeleteHeldObject()
{
    ClearPlaced();
    if (mRemovedParts.empty()) return cTSUserToolObject::DeleteHeldObject();

    // One record stands for all of it.
    cTSUserToolUndoableObject *const first = mRemovedParts.front().Get();
    for (size_t index = 1; index < mRemovedParts.size(); ++index) {
        UserToolBuyBuildHelpers::AddPreChild(first, mRemovedParts[index].Get());
    }
    for (const RecordRef &rebuilt : mRebuiltParts) UserToolBuyBuildHelpers::AddPostChild(first, rebuilt.Get());
    PushUndoable(first);
    mRemovedParts.clear();
    mRebuiltParts.clear();
    cTSUserToolObject::CancelPlacement();
    UserToolBuyBuildHelpers::EnableToolShortcuts(this, false);
    return true;
}

// 0x147480 (folded)
bool cTSUserToolFireplace::CanPlaceAnother() { return false; }

// ---- its price and its icons ----

// 0x69bdce
int32_t cTSUserToolFireplace::GetCost()
{
    if (!mUndoable) return 0;
    return CostOf(mRemovedParts) + CostOf(mRebuiltParts) + CostOf(mReplacedParts) + CostOf(mPlacedParts) +
           mUndoable->GetTotalCost();
}

// 0x69ccdb
void cTSUserToolFireplace::CreatePlacementIcons()
{
    ForgetPlacementIcons();
    if (!mUndoable) return;
    const cRZAutoRefCount<Object> object(ActiveObject());
    if (!object->ForwardsPrimitives() || IsColumn(object.Get())) {
        cTSUserToolObject::CreatePlacementIcons();
        return;
    }
    for (PartRef part = LeadPart(object.Get()); part; part = part->GetNextHost()) {
        AddPlacementIcons(); // the part's
        AddPlacementIcons(); // the chimney's behind it
    }
}

// 0x69e38e
void cTSUserToolFireplace::UpdatePlacementIcons(const GroundCursorPos *position)
{
    if (!mUndoable) return;
    const cRZAutoRefCount<Object> object(ActiveObject());
    if (!object) return;
    if (!object->ForwardsPrimitives() || IsColumn(object.Get())) {
        cTSUserToolObject::UpdatePlacementIcons(position);
        return;
    }

    const double halfAngle = static_cast<float>(object->GetFacingNotch()) * kHalfNotchAngle;
    const float rotation[4] = {0.0f, 0.0f, static_cast<float>(std::sin(halfAngle)),
                               static_cast<float>(std::cos(halfAngle))};
    int32_t stepX, stepUp;
    ChimneyStepUp(object.Get(), &stepX, &stepUp);

    uint32_t pair = 0;
    for (PartRef part = LeadPart(object.Get()); part; part = part->GetNextHost()) {
        int32_t x, y, level;
        part->GetAltTilePosition(&y, &x, &level);
        level += position->level;
        float point[3] = {static_cast<float>(x) + position->x, static_cast<float>(y) + position->y};
        point[2] = objecttool::HighestCornerAround(point[0], point[1], level);
        MovePlacementIcons(pair++, point, rotation);

        point[0] += static_cast<float>(stepX);
        point[1] -= static_cast<float>(stepUp);
        point[2] = objecttool::HighestCornerAround(point[0], point[1], level);
        MovePlacementIcons(pair++, point, rotation);
    }
}

// ---- other tools ----

// 0x69d408
bool cTSUserToolFireplace::IsFireplaceOrElevator(Object *object)
{
    if (ObjectTraits::IsPlacementType76(object)) return true;
    int32_t below, above, kind;
    if (!objecttool::GetLinkData(object, &below, &above, &kind)) return true;
    return kind != kFireplace && kind != kColumn;
}

// 0x69bca2 (folded)
void cTSUserToolFireplace::ChangeToFireplaceOrElevatorTool(Object *)
{
    OnDeactivateTool();
    cTSUserToolElevator::PostObjectToolChosen();
}

// ---- the records ----

// 0x69e674
void cTSUserToolFireplace::ClearPlaced()
{
    CommitAll(&mPlacedParts);
    mBelow.clear();
    mAbove.clear();
}

// 0x69e702
void cTSUserToolFireplace::PutBackTaken()
{
    CommitAll(&mRebuiltParts);
    CommitAll(&mRemovedParts);
}

// 0x69ec4c
void cTSUserToolFireplace::RecordPlacement()
{
    TellLinks(true);
    PushRecords();
}

// 0x69ea0f
void cTSUserToolFireplace::PushRecords()
{
    if (!mUndoable) return;
    for (Records *const before : {&mRemovedParts, &mRebuiltParts, &mReplacedParts}) {
        for (const RecordRef &record : *before) UserToolBuyBuildHelpers::AddPreChild(mUndoable.Get(), record.Get());
        before->clear();
    }
    for (const RecordRef &placed : mPlacedParts) UserToolBuyBuildHelpers::AddPostChild(mUndoable.Get(), placed.Get());
    mPlacedParts.clear();
    mBelow.clear();
    mAbove.clear();
    cTSUserToolObject::RecordPlacement();
}

void cTSUserToolFireplace::TakeAway(Object *object, Records *records)
{
    RecordRef record;
    undorecords::Renew(record, mUndoManager);
    if (record->PickUpObject(object) && record->DeleteObject()) records->push_back(record);
}

RecordRef cTSUserToolFireplace::MakeAgain(const SavedObject &saved, int32_t price)
{
    RecordRef record;
    undorecords::Renew(record, mUndoManager);
    record->CreateObject(saved.guid);
    Object *const object = record->mObject.Get();
    saved.ApplyMaterials(object);
    int32_t facing = saved.facing;
    record->TurnObject(&facing);
    record->PlaceAt(&saved.position, saved.height);
    object->SetAttribute(kPriceAttribute, static_cast<uint16_t>(price));
    record->SetCost(price);
    if (!saved.contents.empty()) PutBackSlotObjects(record.Get(), &saved.contents);
    return record;
}

// ---- the links ----

void cTSUserToolFireplace::Link(int32_t below, int32_t above)
{
    if (below != kNoObject) mAbove[below] = above;
    if (above != kNoObject) mBelow[above] = below;
}

void cTSUserToolFireplace::AddUnder(int32_t id, int32_t *lowest)
{
    Link(id, *lowest);
    Link(kNoObject, id);
    *lowest = id;
}

// 0x69d487
int32_t cTSUserToolFireplace::NeighbourOf(const ObjectIds &neighbours, int32_t id)
{
    const auto found = neighbours.find(id);
    return found == neighbours.end() ? kNoObject : found->second;
}

// 0x69e1e5
void __cdecl cTSUserToolFireplace::TellObjectLinks(Object *object, uint16_t below, uint16_t above)
{
    uint16_t arguments[4] = {below, above};
    object->SetArgument(0, below);
    object->SetArgument(1, above);
    object->NotifyObjectEvent(kLinkedEvent, object->GetObjectId(), arguments, 0, 0);
}

// 0x69e03f
void cTSUserToolFireplace::TellLinks(bool everyTile)
{
    mPlacedParts.push_front(mUndoable);
    for (int round = 0; round < 2; ++round) { // UNKNOWN: why 0x69e03f goes round twice
        for (const RecordRef &record : mPlacedParts) {
            Object *const object = record->mObject.Get();
            const auto below = static_cast<uint16_t>(NeighbourOf(mBelow, IdOf(object)));
            const auto above = static_cast<uint16_t>(NeighbourOf(mAbove, IdOf(object)));
            if (everyTile && object->ForwardsPrimitives()) {
                for (PartRef part = LeadPart(object); part; part = part->GetNextHost()) {
                    TellObjectLinks(part->GetMainObject(), below, above);
                }
            } else {
                TellObjectLinks(object, below, above);
            }
        }
    }
    mPlacedParts.pop_front();
}

// ---- putting up a chimney ----

// 0x69fc90
bool cTSUserToolFireplace::AddPart(uint32_t guid, Records *records, const GroundCursorPos *position, int32_t *facing,
                                   float height, int32_t *id)
{
    RecordRef record;
    undorecords::Renew(record, mUndoManager);
    record->CreateObject(guid);
    mErrors.Reset();
    Object *const object = record->mObject.Get();
    if (!object || !placementrules::CanPlaceObject(object, &position->x, facing, height, &mErrors)) {
        record->Commit();
        record->Shutdown();
        return false;
    }
    record->TurnObject(facing);
    record->PlaceAt(position, height);
    records->push_back(record);
    if (id) *id = IdOf(object);
    return true;
}

cTSUserToolFireplace::ChimneySite cTSUserToolFireplace::SiteFor(Object *fireplace, const GroundCursorPos *position,
                                                                bool behind)
{
    GroundCursorPos spot;
    SnapPosition(&spot, position);
    int32_t stepX = 0;
    int32_t stepY = 0;
    if (behind) ChimneyStep(fireplace, &stepX, &stepY);

    const auto isBuiltOn = [&spot](int32_t level) {
        const GroundCursorPos point{spot.x, spot.y, level};
        worldmath::TileQuadrant quarter{};
        worldmath::PositionToTileQuadrant(&quarter, &point.x);
        const WorldTile tile{quarter.x, quarter.y, quarter.level, static_cast<int8_t>(quarter.quadrant)};
        return worldstructure::StructureOrRoofAt(&tile, nullptr);
    };
    const int32_t maxLevel = worldsvc::GetWorldDB()->GetMaxLevel();
    int32_t level = spot.level;
    while (level <= maxLevel && isBuiltOn(level)) ++level;
    const int32_t top = std::min(std::max(level - 1, spot.level), maxLevel);

    return {spot.x + static_cast<float>(stepX), spot.y + static_cast<float>(stepY), spot.level, top,
            fireplace->GetFacingNotch()};
}

bool cTSUserToolFireplace::AddChimneyTop(ChimneySite *site, Records *records, int32_t *level, int32_t *lowestId)
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    GroundCursorPos at = site->At(site->top);
    if (site->top > site->level) {
        // Through the roof, from the highest part down.
        *level = site->top - 1;
        const WorldPoint point = PointOf(at);
        const float roof = static_cast<cIWorldRoof *>(world->GetRoofs())->TopRoofHeight(at.x, at.y, nullptr, true);
        const auto reach = static_cast<float>(roof - worldheights::GroundHeightAt(&point) + kHeightOverRoof);
        for (float height = std::floor(std::max(kLeastTopHeight, reach)); height >= 0.0f; height -= 1.0f) {
            const uint32_t guid = NearlyEqual(height, 0.0f) ? mGuids.topFP : mGuids.top;
            int32_t id;
            if (!AddPart(guid, records, &at, &site->facing, height, &id)) return false;
            AddUnder(id, lowestId);
        }
        return true;
    }

    // One part, on the next level; the world grows for it if it may.
    *level = site->top;
    uint32_t guid = mGuids.topFP;
    float height = 0.0f;
    if (site->top < world->GetMaxLevel()) {
        ++at.level;
    } else if (site->top < worldlot::MinGradeOrDefault()) {
        world->SetLevels(world->GetMinLevel(), world->GetMaxLevel() + 1);
        ++at.level;
    } else {
        guid = mGuids.top;
        height = site->HeightToNextLevel();
    }
    int32_t id;
    if (!AddPart(guid, records, &at, &site->facing, height, &id)) return false;
    AddUnder(id, lowestId);
    return true;
}

bool cTSUserToolFireplace::PutUpChimney(Object *fireplace, const GroundCursorPos *position)
{
    const bool isColumn = IsColumn(fireplace);
    ChimneySite site = SiteFor(fireplace, position, !isColumn);
    if (site.IsTooLow()) return false;
    int32_t level;
    int32_t above = kNoObject;
    if (!AddChimneyTop(&site, &mPlacedParts, &level, &above)) return false;

    // The fireplace is under the chimney's segment on its own level; one that stands in the chimney's place, under all of it.
    const int32_t levelOver = isColumn ? site.level + 1 : site.level;
    const int32_t lowest = isColumn ? levelOver : 0;
    if (isColumn && level < lowest) AddUnder(IdOf(fireplace), &above);

    cIWorldDB *const world = worldsvc::GetWorldDB();
    auto *const roofs = static_cast<cIWorldRoof *>(world->GetRoofs());
    for (; level >= lowest; --level) {
        const GroundCursorPos at = site.At(level);
        // Under the fireplace it goes down to the first room or roof, or to the ground.
        if (level < site.level) {
            const WorldPoint point = PointOf(at);
            if (world->GetPartitions()->GetRoomAtPosition(&at.x, 1, true) != 0 || roofs->HasRoofAt(&point, true)) break;
        }
        uint32_t guid = mGuids.segment;
        if (level == 0 && level != site.level) {
            WorldTile tile = TileOf(at);
            tile.segments = kWholeTile;
            if (worldheights::TileHasDeckKind2(&tile) || IsOverFoundation(&at)) guid = mGuids.foundation;
        }
        int32_t id;
        if (!AddPart(guid, &mPlacedParts, &at, &site.facing, 0.0f, &id)) return false;
        if (!AreTilesClear(mPlacedParts.back()->mObject.Get())) return false;
        AddUnder(id, &above);
        if (level == levelOver) AddUnder(IdOf(fireplace), &above);
    }
    return true;
}

// 0x69ce13
bool cTSUserToolFireplace::BuildChimney(Records *records, int32_t *lowestId, const GroundCursorPos *position)
{
    ChimneySite site = SiteFor(ActiveObject(), position, true);
    Records parts; // from the top to the bottom
    int32_t level;
    int32_t above = kNoObject;
    // ORIGINAL-BUG: when a part may not stand there, the ones that were put up before it stay on the lot: their records are
    // dropped without a Shutdown.
    if (!AddChimneyTop(&site, &parts, &level, &above)) return false;
    for (; level >= site.level; --level) {
        const GroundCursorPos at = site.At(level);
        int32_t id;
        if (!AddPart(mGuids.segment, &parts, &at, &site.facing, 0.0f, &id)) return false;
        if (level == site.level) *lowestId = id;
        AddUnder(id, &above);
    }
    if (*lowestId != kNoObject) records->insert(records->end(), parts.rbegin(), parts.rend());
    return true;
}

// ---- a chimney that is there ----

// 0x69da49
bool cTSUserToolFireplace::HasChimneyBehind(Object *object)
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    for (PartRef part = LeadPart(object); part; part = part->GetNextHost()) {
        const WorldTile tile = TileOf(ChimneyPosition(part->GetMainObject()));
        const int32_t count = world->CountObjects(&tile);
        for (int32_t index = 0; index < count; ++index) {
            Object *const other = ObjectOf(world->GetObjectAt(index, &tile, true));
            int32_t below;
            if (IsChimney(other, &below) || IsChimneyTop(other, &below)) return true;
        }
    }
    return false;
}

// 0x69dd62
bool cTSUserToolFireplace::FindChimney(Object *object, int32_t *id)
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    int parts = 0;
    int found = 0;
    for (PartRef part = LeadPart(object); part; part = part->GetNextHost()) {
        const WorldTile tile = TileOf(ChimneyPosition(part->GetMainObject()));
        const int32_t count = world->CountObjects(&tile);
        for (int32_t index = 0; index < count; ++index) {
            Object *const other = ObjectOf(world->GetObjectAt(index, &tile, true));
            int32_t below;
            const bool isThere = IsChimney(other, &below) ||
                                 (IsChimneyTop(other, &below) && NearlyEqual(other->GetStandingHeight(), 0.0f));
            if (!isThere) continue;
            if (parts == 0 && other->ForwardsPrimitives()) *id = IdOf(LeadPart(other)->GetMainObject());
            if (below != kNoObject && IsFireplace(ObjectOf(below))) {
                mRefusal = kHasFireplace;
                return false;
            }
            ++found;
        }
        ++parts;
    }
    return parts == found;
}

// 0x69cbac
void cTSUserToolFireplace::ListChain(Object *object, Chain *chain)
{
    // What the object is in the chain, and its neighbours.
    const auto describe = [](Object *part, int32_t *below, int32_t *above) {
        ChainPart link;
        objecttool::GetLinkData(part, below, above, &link.kind);
        link.id = IdOf(part);
        link.price = static_cast<int16_t>(part->GetAttribute(kPriceAttribute));
        return link;
    };
    int32_t below, above, back;
    chain->clear();
    chain->push_back(describe(object, &below, &above));
    while (above != kNoObject) {
        Object *const part = ObjectOf(above);
        if (!part) break;
        chain->push_back(describe(part, &back, &above));
    }
    while (below != kNoObject) {
        Object *const part = ObjectOf(below);
        if (!part) break;
        chain->push_front(describe(part, &below, &back));
    }
}

// 0x69dc68
bool cTSUserToolFireplace::IsWholeChain(const Chain *chain)
{
    int fireplaces = 0;
    for (const ChainPart &link : *chain) {
        if (link.kind == kColumn) return true;
        if (link.kind == kFireplace) ++fireplaces;
    }
    return fireplaces == 1;
}

// 0x69d334
void cTSUserToolFireplace::RemoveChain(Chain *chain)
{
    for (const ChainPart &link : *chain) TakeAway(ObjectOf(link.id), &mRemovedParts);
    chain->clear();
}

// 0x69c66d
void cTSUserToolFireplace::RebuildRest(Chain *chain, Records *records, int32_t pickedId)
{
    mRebuiltParts.clear();
    for (const ChainPart &link : *chain) {
        Object *const object = ObjectOf(link.id);
        const SavedObject saved(this, object, &mRemovedParts);
        TakeAway(object, &mRemovedParts);
        if (link.id != pickedId) records->push_back(MakeAgain(saved, link.price));
    }

    int32_t below = kNoObject;
    for (const RecordRef &record : *records) {
        const int32_t id = IdOf(record->mObject.Get());
        Link(below, id);
        below = id;
    }
    Link(below, kNoObject);
    for (const RecordRef &record : *records) {
        Object *const object = record->mObject.Get();
        const int32_t id = IdOf(object);
        TellObjectLinks(object, static_cast<uint16_t>(NeighbourOf(mBelow, id)),
                        static_cast<uint16_t>(NeighbourOf(mAbove, id)));
    }
    mBelow.clear();
    mAbove.clear();
}

// 0x69bfed
void cTSUserToolFireplace::InsertIntoChain(Chain *chain, Records *records, int32_t targetId,
                                           const GroundCursorPos *position)
{
    // The parts line up with the last fireplace under them: they face as it does and are where its chimney is.
    int32_t facing = 0;
    GroundCursorPos chimney{-1.0f, -1.0f, 0};
    const auto lineUpWith = [&facing, &chimney](Object *object) {
        facing = object->GetFacingNotch();
        chimney = ChimneyPosition(object);
    };

    bool isFirst = true;
    for (auto link = chain->cbegin(); link != chain->cend();) {
        const ChainPart part = *link;
        Object *const object = ObjectOf(part.id);
        SavedObject saved(this, object, &mReplacedParts);
        if (part.id == targetId && part.kind == kChimneyTop) {
            for (; link != chain->cend(); ++link) TakeAway(ObjectOf(link->id), &mReplacedParts);
            int32_t lowest = kNoObject;
            if (BuildChimney(records, &lowest, position)) {
                targetId = lowest;
                break;
            }
        } else if (part.id == targetId) {
            lineUpWith(ActiveObject());
        } else if (part.kind == kFireplace || isFirst) {
            lineUpWith(object);
        }
        if (facing != saved.facing) {
            saved.position.x = chimney.x;
            saved.position.y = chimney.y;
            saved.facing = facing;
        }
        TakeAway(object, &mReplacedParts);
        records->push_back(MakeAgain(saved, part.price));
        if (part.id == targetId) targetId = IdOf(records->back()->mObject.Get());
        isFirst = false;
        // ORIGINAL-BUG: when BuildChimney fails, the top parts are gone and `link` is at the end already; the original steps
        // on from there, which is round to the bottom, and makes the whole chain a second time.
        link = link == chain->cend() ? chain->cbegin() : std::next(link);
    }

    int32_t below = kNoObject;
    const auto stack = [this, &below](int32_t id) {
        Link(below, id);
        below = id;
    };
    for (const RecordRef &record : *records) {
        const int32_t id = IdOf(record->mObject.Get());
        if (id == targetId) stack(IdOf(mUndoable->mObject.Get()));
        stack(id);
    }
    Link(below, kNoObject);
}

// ---- what stands in a part's slots ----

// 0x69bcb8
void cTSUserToolFireplace::RemoveSlotObjects(Object *object, Records *removed, SlotContents *contents)
{
    const auto count = static_cast<int32_t>(object->GetSlotCount());
    for (int32_t index = 0; index < count; ++index) {
        auto *const slot = static_cast<ifaces::cITSObjectSlot *>(object->GetSlot(index));
        if (!slot || slot->GetOccupantId() == 0) continue;
        (*contents)[index] = GuidOfObject(slot->GetOccupantId());
        if (Object *const occupant = object->GetSlotObject(index)) TakeAway(occupant, removed);
    }
}

// 0x69b9ef
void cTSUserToolFireplace::PutBackSlotObjects(cTSUserToolUndoableObject *record, const SlotContents *contents)
{
    for (const auto &[slot, guid] : *contents) {
        RecordRef occupant;
        undorecords::Renew(occupant, mUndoManager);
        occupant->CreateObject(guid);
        occupant->PlaceInSlot(record->mObject.Get(), static_cast<int16_t>(slot));
        UserToolBuyBuildHelpers::AddPostChild(record, occupant.Get());
    }
}

// ---- the rest ----

// 0x69e7ec
void cTSUserToolFireplace::ShowErrors() { UserToolBuyBuildHelpers::ShowSnapErrors(this, &mErrors, 1); }

// 0x69e7fb
void cTSUserToolFireplace::PostPickedUp(Object *object)
{
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(kFireplacePickedUpMessage);
    message->SetData1(IdOf(object));
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(message.Get(), false);
}

// 0x69dc96
bool __cdecl cTSUserToolFireplace::IsChimney(Object *object, int32_t *below)
{
    return PartKindOf(object, below) == kChimney;
}

// 0x69dcc8
bool __cdecl cTSUserToolFireplace::IsChimneyTop(Object *object, int32_t *below)
{
    return PartKindOf(object, below) == kChimneyTop;
}

// 0x69dcfa
bool __cdecl cTSUserToolFireplace::IsFireplace(Object *object) { return IsOfKind(object, kFireplace); }

// 0x69dd2e
bool __cdecl cTSUserToolFireplace::IsColumn(Object *object) { return IsOfKind(object, kColumn); }

// 0x69d7c5
void __cdecl cTSUserToolFireplace::ChimneyStep(Object *object, int32_t *x, int32_t *y)
{
    *x = 0;
    *y = 0;
    switch (object->GetFacingNotch()) {
    case 0: *y = -1; break;
    case 2: *x = 1; break;
    case 4: *y = 1; break;
    case 6: *x = -1; break;
    }
}

// 0x69d777
void __cdecl cTSUserToolFireplace::ChimneyStepUp(Object *object, int32_t *x, int32_t *up)
{
    int32_t y;
    ChimneyStep(object, x, &y);
    *up = -y;
}

// 0x69d4b0
void cTSUserToolFireplace::FindChimneyGuids(const char *fireplaceName, ChimneyGuids *guids)
{
    guids->segment = 0;
    guids->top = 0;
    guids->foundation = 0;
    cITSCatalog *const catalog = TSGlobals()->GetCatalog();
    const uint32_t count = catalog->GetFireplaceCount();
    for (uint32_t index = 0; index < count; ++index) {
        auto *const product = static_cast<cITSProductFireplace *>(catalog->GetFireplaceAt(index));
        if (_stricmp(fireplaceName, product->GetMantleObjectName()) == 0) FindGuids(product, guids);
    }
}

// 0x69d73f
uint32_t __cdecl cTSUserToolFireplace::GuidOfObject(int16_t id)
{
    Object *const object = ObjectOf(id);
    return object ? object->GetObjectInfo()->GetLinkedInfo()->GetDataId() : 0;
}

// 0x69bab2
bool __cdecl cTSUserToolFireplace::FitsBetweenWalls(Object *object)
{
    if (!object) return false;
    if (!object->ForwardsPrimitives()) return true;
    nTSWorld::cIPartitionManager *const partitions = worldsvc::GetWorldDB()->GetPartitions();
    if (!partitions) return true;

    TileEdgeSegmentSet sides;
    for (PartRef part = LeadPart(object); part; part = part->GetNextHost()) {
        const WorldTile tile = TileOf(PositionOf(part->GetMainObject()));
        WallSegment tileSides[kTileSides];
        ListTileSides(&tile, tileSides);
        for (const WallSegment &side : tileSides) {
            const bool isBetweenParts = !sides.insert(side).second;
            if (isBetweenParts && partitions->HasWallSegment(&side)) return false;
        }
    }
    return true;
}

// 0x69d5b6
void __cdecl cTSUserToolFireplace::ListTileSides(const WorldTile *tile, WallSegment *sides)
{
    const auto left = static_cast<float>(tile->x);
    const auto bottom = static_cast<float>(tile->y);
    const auto right = static_cast<float>(tile->x + 1);
    const auto top = static_cast<float>(tile->y + 1);
    const int32_t level = tile->level;
    const WallSegment around[kTileSides] = {
        {{left, bottom, level}, {right, bottom, level}},
        {{left, bottom, level}, {left, top, level}},
        {{right, bottom, level}, {right, top, level}},
        {{right, top, level}, {left, top, level}},
    };
    for (int side = 0; side < kTileSides; ++side) worldrect::CanonicalSegment(&sides[side].from.x, &around[side].from.x);
}

// 0x69dbca
bool __cdecl cTSUserToolFireplace::IsOverFoundation(const GroundCursorPos *position)
{
    if (position->level != 0) return false;
    const WorldPoint here = PointOf(*position);
    const WorldPoint over{position->x, position->y, 1};
    const auto ground = static_cast<float>(worldheights::GroundHeightAt(&over));
    const auto room = static_cast<float>(ground - worldheights::GroundHeightAt(&here));
    return !NearlyEqual(room, worldsvc::GetWorldDB()->GetWallHeight());
}

// 0x69dfe4
bool __cdecl cTSUserToolFireplace::IsClearTile(const WorldTile *tile)
{
    if (tile->level == 0 && worldheights::IsSunkenTile(&tile->x)) return false;
    const int32_t count = worldsvc::GetWorldDB()->CountObjects(tile);
    for (int32_t index = 0; index < count; ++index) {
        auto *const object = static_cast<Object *>(worldobjects::TileObject(index, tile, 1));
        if (object && !(object->GetAttribute(kPlacementAttribute) & kLetsChimneyThrough)) return false;
    }
    return true;
}
