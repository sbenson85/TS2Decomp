// cTSUserToolStandardAction (src/ts/cTSUserToolStandardAction.h): the cursor and its tooltip, and the clicks on the lot.
// Built for size, as the original is.
#include "ts/cTSUserToolStandardAction.h"

#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeSim.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "sg/DesignMode.h"
#include "sg/DetailObject.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/SgSystemService.h"
#include "sg/cGeometryNode.h"
#include "sg/cIDisplayList.h"
#include "sg/cIPerson.h"
#include "sg/cObject.h"
#include "sg/cSceneManager.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "ts/GoHerePlacement.h"
#include "ts/NeighborQueries.h"
#include "ts/PersonOnLot.h"
#include "ts/StandardActionQueries.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSString.h"
#include "ui/BoolSettings.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSWinSceneGraph.h"
#include "world/ObjectPlacement.h"
#include "world/ObjectPlacementChecks.h"
#include "world/SnapState.h"
#include "world/WorldHeights.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/cPartitionManager.h"
#include "world/cWorldDB.h"

#include <cfloat>
#include <cstring>

using nTSWorld::WorldPoint;
using nTSWorld::WorldTile;
using namespace standardaction;

namespace {

// Messages.
constexpr uint32_t kSelectedPersonChanged = 0x93;
constexpr uint32_t kWeatherChanged = 0x122ced69;
constexpr uint32_t kWeatherShown = 0x522ced95;

// Mouse events, and the bit of their flags for the shift key.
constexpr uint32_t kMouseMoved = 3;
constexpr uint32_t kMouseDown = 4;
constexpr uint32_t kMouseDragged = 10;
constexpr uint32_t kShiftKey = 1u << 25;

// What the cursor says a click does.
constexpr uint32_t kCursorGoHere = 0x2b;
constexpr uint32_t kCursorTalk = 0x2c;
constexpr uint32_t kCursorUse = 0x2d; // also: visit the lot
constexpr uint32_t kCursorNothing = 0x2e;

constexpr uint32_t kTooltipDuration = 0; // not used by the tooltips
constexpr int32_t kTooltipStyle = 1;

// Kinds of object (cTSObject::ObjectKind, and attribute 0x3b).
constexpr int32_t kModularStairs = 0x13;
constexpr uint32_t kPlacementTypeAttribute = 0x3b;
constexpr uint16_t kPlacementTypeA7 = 0xa7;

constexpr uint32_t kSceneObjectClass = 0xfa1c39f7;
constexpr int32_t kLitDrawMode = 9;

// The box that the snow is not drawn in.
constexpr uint32_t kShapeClass = 0xfc6eb1f7;
constexpr uint32_t kShapeIid = 0x3c6eb1f0;
constexpr uint32_t kShapeRefNodeClass = 0x65245517;
constexpr uint32_t kShapeRefNodeIid = 0xa516cd10;
constexpr float kXRayBoxLow[3] = {-1.5f, -1.5f, -1.25f};
constexpr float kXRayBoxHigh[3] = {1.5f, 1.5f, 1.25f};
constexpr float kNowhere[3] = {FLT_MAX, FLT_MAX, FLT_MAX};
constexpr float kDisplayListScale = 1.0f / 64.0f;

// How far from the objects and walls a sim is sent.
constexpr float kObjectMargin = 0.4f;
constexpr float kWallMargin = 0.45f;

constexpr uint32_t kLotEdgeRoad = 1;
constexpr uint32_t kLotRoad = 4;

constexpr uint32_t kCanUseOpenAirTree = 0x5d4;

constexpr int16_t kOutdoors = 0; // the room

// Definition field 0x4b of the objects whose tooltip has more than a name.
constexpr uint32_t kDefinitionTypeField = 0x4b;
constexpr int16_t kPlant = 0xa5;
constexpr int16_t kOrchardTree = 0xac;
constexpr int16_t kHotelRoomDoor = 0xb7;
constexpr int16_t kApartmentDoor = 0xcc;

// A plant's quality and what grows on it, as its owner words tell; the pictures are a row of 16 for each quality.
constexpr uint32_t kPlantQualityWord = 1;
constexpr uint32_t kTreeQualityWord = 0xb;
constexpr uint32_t kProduceWord = 0xc;
constexpr uint32_t kProduceIcons = 0xdafe0400;
constexpr uint32_t kIconsPerQuality = 16;

constexpr uint32_t kLiveTextGroup = 0x7f96c284;
constexpr uint16_t kPlantTable = 0xef;
constexpr uint16_t kFirstQualityEntry = 0x29;
constexpr uint16_t kApartmentTable = 0xf1;
constexpr uint16_t kVacantEntry = 1;

constexpr uint32_t kLotTypeHotel = 5;
constexpr uint32_t kLotTypeApartment = 9;

// Holds what an interface query on a scene object filled in. Scene objects have two faces that count, so the count is taken
// through the node's.
template <class SceneObject> class SceneObjectRef {
public:
    SceneObjectRef() = default;
    SceneObjectRef(const SceneObjectRef &) = delete;
    SceneObjectRef &operator=(const SceneObjectRef &) = delete;
    ~SceneObjectRef()
    {
        if (mObject) static_cast<nGZSceneGraph::cICompositionTreeNode *>(Get())->Release();
    }
    void **AsPPVoid() { return &mObject; } // once, while empty
    SceneObject *Get() const { return static_cast<SceneObject *>(mObject); }

private:
    void *mObject = nullptr;
};

struct TableText : cTSString {
    TableText(uint16_t table, uint16_t entry, uint32_t group) { Construct(table, entry, group, kStringTableType); }
};

cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

nTSSG::cISceneManager *SceneManager() { return static_cast<nTSSG::cISceneManager *>(nTSSG::GetCachedSceneManager()); }

ifaces::GscObjectTable *ObjectTable() { return TSGlobals()->GetObjectTable(); }

ifaces::cTSObject *FindObject(int16_t id) { return static_cast<ifaces::cTSObject *>(ObjectTable()->FindObject(id)); }

uint32_t GuidOf(ifaces::cTSObject *thing) { return thing->GetObjectInfo()->GetDataId(); }

WorldTile TileAt(const WorldPoint &point)
{
    WorldTile tile = {};
    worldmath::PositionToTile(&tile.x, &point.x);
    return tile;
}

// Where the snow is taken away.
void SetXRayPosition(const float *position)
{
    static_cast<nGZSceneGraph::cIDisplayList *>(nGZSceneGraph::GetDetailObject())->SetVector14c(position);
}

void RemoveXRayBox(nGZSceneGraph::cIShape *shape)
{
    nGZSceneGraph::cShapeLodInfo info;
    if (static_cast<nGZSceneGraph::cShapeLodInfo *>(shape->GetRenderInfo(&info))->mPartCount == 1) shape->RemovePart(0);
}

// The object or its model may be gone.
void SetDrawModeOf(int32_t objectId, int32_t drawMode)
{
    auto *const object = static_cast<ifaces::cTSObject *>(DesignMode::ObjectById(static_cast<int16_t>(objectId)));
    if (!object) return;
    SceneObjectRef<nTSSG::cIObject> model;
    if (object->FindModelInterface(kSceneObjectClass, nTSSG::cIObject::kIid, model.AsPPVoid()) && model.Get())
        model.Get()->SetDrawMode(drawMode);
}

// The object that the node is a part of (uncounted), or null.
nTSSG::cIObject *SceneObjectAt(nTSSG::cIObject *node)
{
    SceneObjectRef<nTSSG::cIObject> object;
    reinterpret_cast<nGZSceneGraph::NodeInterfaceRef *>(object.AsPPVoid())->AssignNearestOfKind(node, nTSSG::cIObject::kIid);
    return object.Get();
}

int16_t DefinitionTypeOf(ifaces::cTSObject *thing)
{
    ifaces::TokenObjectInfo *const info = thing->GetObjectInfo();
    ifaces::cITSObjectDefinition *const definition = info ? info->GetDefinition() : nullptr;
    return definition ? static_cast<int16_t>(definition->GetField(kDefinitionTypeField)) : -1;
}

// The lot being played is a hotel or an apartment.
bool IsLotWithFlats(cITSLotInfo *lot)
{
    if (!lot) return false;
    const uint32_t type = static_cast<cITSBaseLotInfo *>(lot->GetBaseLotInfo())->GetLotType();
    return type == kLotTypeHotel || type == kLotTypeApartment;
}

// Adds how a plant or orchard tree is doing. The picture of what grows on it.
uint32_t DescribePlant(ifaces::cTSObject *plant, bool isTree, cRZString *text)
{
    const int32_t quality = plant->GetOwner2Word(isTree ? kTreeQualityWord : kPlantQualityWord);
    const int32_t produce = plant->GetOwner2Word(kProduceWord);
    const TableText state(kPlantTable, static_cast<uint16_t>(kFirstQualityEntry + quality), kLiveTextGroup);
    if (!state.mString.IsEmpty()) {
        text->Append("\n");
        text->Append(*state.AsInterface());
    }
    return kProduceIcons + quality * kIconsPerQuality + produce;
}

// Who lives behind the door of a hotel room or an apartment, in place of its name: the household, or a single sim. The
// name stays when the door does not tell.
void DescribeResident(ifaces::cTSObject *door, cRZString *text)
{
    if (!door->RunTreeByName(door->GetTreeOwner(), door->GetObjectId(), const_cast<char *>("CT - Get Resident NID"),
                             nullptr, 0, 0, 0))
        return;
    const int16_t resident = door->GetArgument(0);
    if (resident < 0) {
        *text = *TableText(kApartmentTable, kVacantEntry, kLiveTextGroup).AsInterface();
        return;
    }
    const cRZAutoRefCount<ifaces::cITSPerson> person(FindPersonOnLot(resident));
    if (!person) return;
    cRZString name;
    if (HasHouseholdNumber(person.Get())) {
        if (cITSFamily *const family = FamilyOfNeighbor(static_cast<int16_t>(person->GetSimRow())))
            name.Append(*family->GetName()->AsInterface());
    }
    if (name.IsEmpty())
        As<cITSObjectSelector>(person->GetSimObject()->GetObjectInfo())->CopyCatalogDescription(&name);
    *text = *name.AsInterface();
}

} // namespace

// ---- life cycle ----

// 0x68b641
cTSUserToolStandardAction::cTSUserToolStandardAction()
    : mMousePos{0, 0}, // DEVIATION(init): 0x68b641 leaves it and what HasInteractions keeps (+0x38, +0x39) unset
      mHoveredObject(nullptr),
      mSelectedPerson(nullptr),
      mHasInteractions(false),
      mShiftHeld(false),
      mDeepSnow(false),
      mNamedObject(nullptr),
      mNormalDrawMode(0),
      mLitObjectId(-1),
      mTooltipShown(false)
{
    mMessageIds.insert(kSelectedPersonChanged);
    mMessageIds.insert(kWeatherShown);
    mMessageIds.insert(kWeatherChanged);
}

// 0x68b6ca
cTSUserToolStandardAction::~cTSUserToolStandardAction() noexcept = default;

// 0x68be6a
cIGZUnknown *__cdecl cTSUserToolStandardAction::Create() { return new cTSUserToolStandardAction; }

// 0x68be9c
uint32_t cTSUserToolStandardAction::UnidentifiedSlot15() { return kClassId; }

// 0x68c50a
bool cTSUserToolStandardAction::Init(uint32_t argument)
{
    cTSUserToolBase::Init(argument);
    mMarker = FindObject(CreateMarker(0));
    mMessageIds.AddNotifications(MessageTarget(), nullptr);
    return true;
}

// 0x68e207
bool cTSUserToolStandardAction::Shutdown()
{
    if (mMarker) {
        const uint16_t id = mMarker->GetObjectId();
        mMarker = nullptr;
        cITSGlobals *const globals = TSGlobals();
        ifaces::GscObjectTable *const objects = globals ? globals->GetObjectTable() : nullptr;
        if (objects) objects->DeleteObject(id);
    }
    mMessageIds.RemoveNotifications(MessageTarget(), nullptr);
    LightObject(nullptr, false);
    return true;
}

// 0x68b753
bool cTSUserToolStandardAction::SetActive(uint32_t active)
{
    if (static_cast<uint8_t>(active) != 0) {
        CreateXRayCursor();
        mDeepSnow = HasDeepSnow();
    } else {
        RemoveAllTooltips();
        RemoveXRayCursor();
        mDeepSnow = false;
    }
    return true;
}

// 0x68bdb7
bool cTSUserToolStandardAction::UnidentifiedSlot3(uint32_t message)
{
    if (message == 0) return false;
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (!reinterpret_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid())) return false;
    switch (standard->GetType()) {
    case kSelectedPersonChanged:
        if (standard->GetData2() == 0) break;
        mSelectedPerson = SelectedPerson();
        UpdateCursor(mMousePos, false);
        return true;
    case kWeatherChanged:
    case kWeatherShown:
        mDeepSnow = HasDeepSnow();
        return true;
    }
    return cTSUserToolBase::UnidentifiedSlot3(message);
}

// ---- the cursor ----

// 0x68bc73
void cTSUserToolStandardAction::CreateXRayCursor()
{
    if (mXRayNode) return;
    GZCOM()->GetClassObject(kShapeClass, kShapeIid, mXRayShape.AsPPVoid());
    GZCOM()->GetClassObject(kShapeRefNodeClass, kShapeRefNodeIid, mXRayNode.AsPPVoid());
    mXRayNode->AddShape(mXRayShape.Get());

    cRZAutoRefCount<nGZSceneGraph::cIGeometryNode> box;
    nGZSceneGraph::MakeBoxMesh(box.AsOut(), kXRayBoxLow, kXRayBoxHigh);
    RemoveXRayBox(mXRayShape.Get());
    mXRayShape->AddPart(box.Get(), 0);
    nGZSceneGraph::BindNamedBuilderItems("XrayCursorBoxDirtyRectMaterial", box.Get(), mXRayShape.Get());
    SceneManager()->AddNode(mXRayNode.Get());
}

// 0x68dbc5
void cTSUserToolStandardAction::RemoveXRayCursor()
{
    if (!mXRayNode) return;
    RemoveXRayBox(mXRayShape.Get());
    SceneManager()->RemoveNode(mXRayNode.Get());
    mXRayNode->RemoveShape(mXRayShape.Get());
    mXRayNode = nullptr;
    mXRayShape = nullptr;
}

// 0x68b782
void cTSUserToolStandardAction::UpdateCursor(const int32_t *pos, bool shiftHeld)
{
    uint32_t cursor = kCursorNothing;
    cRZString lotName;
    float point[3] = {};
    nTSSG::cIObject *const picked = PickObject(pos[0], pos[1], false, point, nullptr);

    SetXRayPosition(kNowhere);
    if (mXRayNode) mXRayNode->SetTranslation(kNowhere);

    // Pets, and sims that have a mind of their own just now, take no orders.
    const bool takesNoOrders = mSelectedPerson && (mSelectedPerson->IsPet() || mSelectedPerson->GetPersonFlags9EBit3() ||
                                                   mSelectedPerson->IsAutonomyForced());
    if (!takesNoOrders || Toolbar()->ControlsPets()) {
        if (picked) {
            PointAtObject(picked, point, shiftHeld, &cursor);
        } else if (ObjectTable() && SelectedPerson()) {
            PointAtGroundOrLot(pos, shiftHeld, point, &cursor, &lotName);
        }
    }

    mSceneGraphWin->SetCursor(cursor);
    LightObject(picked, cursor == kCursorUse);
    if (!lotName.IsEmpty()) {
        RemoveAllTooltips();
        ShowName(*lotName.AsInterface(), point, 0);
    } else {
        UpdateObjectTooltip(picked, point);
    }
}

void cTSUserToolStandardAction::PointAtObject(nTSSG::cIObject *picked, const float *point, bool shiftHeld, uint32_t *cursor)
{
    Object *const object = picked->NearestPart(point);
    SetAskedWithShiftOnParts(object, shiftHeld);
    if (HasInteractions(object, shiftHeld)) {
        SceneObjectRef<nTSSG::cIPerson> person;
        const bool isPerson = static_cast<nGZSceneGraph::cICompositionTreeNode *>(picked)->QueryInterface(nTSSG::cIPerson::kIid,
                                                                                                         person.AsPPVoid());
        *cursor = isPerson ? kCursorTalk : kCursorUse;
    } else if (object->ObjectKind() == kModularStairs) {
        *cursor = kCursorGoHere;
    }
}

void cTSUserToolStandardAction::PointAtGroundOrLot(const int32_t *pos, bool shiftHeld, float *point, uint32_t *cursor,
                                                   cRZString *lotName)
{
    mHoveredObject = nullptr;
    WorldPoint ground = {-1.0f, -1.0f, 0};
    if (PickLotGround(pos[0], pos[1], &ground)) {
        *cursor = kCursorGoHere;
        worldmath::WithGroundHeight(point, &ground.x);
        auto *const partitions = static_cast<nTSWorld::cIPartitionManager *>(GetWallPartitions());
        if (partitions->GetRoomAtPosition(&ground.x, 0, true) == kOutdoors && mDeepSnow && Toolbar()->ShowsXRayCursor()) {
            const float scaled[3] = {point[0] * kDisplayListScale, point[1] * kDisplayListScale, point[2] * kDisplayListScale};
            SetXRayPosition(scaled);
            // DEVIATION(null-guard): 0x68ba3a dereferences mXRayNode unchecked; weather + selection messages can reach here inactive.
            if (mXRayNode) mXRayNode->SetTranslation(point);
        }
        return;
    }

    const WorldTile tile = TileAt(ground);
    if (IsOpenAirTile(&tile) && CanUseOpenAir(mSelectedPerson, shiftHeld)) {
        *cursor = kCursorUse;
        worldmath::WithGroundHeight(point, &ground.x);
        return;
    }

    cITSNeighborhoodInfo *const hood = static_cast<cITSGameStateController *>(GetGameStateController())->GetNeighborhoodInfo();
    if (!hood || hood->MatchesName("Tutorial")) return;
    bool clickable = true;
    ReadBoolSetting("clickableLotImposters", &clickable);
    cRZAutoRefCount<cITSLotInfo> lot;
    if (!clickable || !PickLotImposter(pos, point, mSceneGraphWin, kLotInfoIid, lot.AsPPVoid())) return;
    *cursor = kCursorUse;
    cITSFamily *const family = As<cITSFamilyManager>(TSGlobals()->GetFamilyManager())->FindFamilyByLot(lot->GetLotNumber());
    *lotName = family ? *family->GetName()->AsInterface() : *static_cast<cIGZString *>(lot->GetBaseName());
}

void cTSUserToolStandardAction::ShowName(const cIGZString &text, const float *point, uint32_t icon)
{
    const float where[3] = {point[0], point[1], point[2]};
    ShowTooltipAt(&text, where, kTooltipDuration, kTooltipStyle, nullptr, icon);
    mTooltipShown = true;
}

// 0x68e260
void cTSUserToolStandardAction::LightObject(nTSSG::cIObject *picked, bool lit)
{
    const int32_t id = picked ? static_cast<int16_t>(picked->GetOwner()->GetObjectId()) : -1;
    if (id == mLitObjectId) return;
    if (mLitObjectId != -1) {
        SetDrawModeOf(mLitObjectId, mNormalDrawMode);
        mLitObjectId = -1;
    }
    if (picked && lit) {
        mNormalDrawMode = picked->GetDrawMode();
        picked->SetDrawMode(kLitDrawMode);
        mLitObjectId = id;
    }
}

// 0x68dce7
void cTSUserToolStandardAction::UpdateObjectTooltip(nTSSG::cIObject *picked, const float *point)
{
    nTSSG::cIObject *named = picked ? SceneObjectAt(picked) : nullptr;
    if (IsFirstPersonCamera()) named = nullptr;

    cITSMainToolbar *const toolbar = Toolbar();
    const bool namesEverything = toolbar && toolbar->Unidentified9F(); // with the object's id
    Object *const object = named ? named->GetOwner() : nullptr;
    const bool isNamed = object && (object->IsPersonOrHasField2B() || IsNamedToPlayer(object));
    const bool isOutOfStock = isNamed && IsOutOfStockSign(object);
    if (!namesEverything && !isNamed) named = nullptr;

    if (named == mNamedObject) return;
    if (mTooltipShown) RemoveAllTooltips();
    if (named) {
        cRZString name;
        if (isOutOfStock) {
            if (!DescribeOutOfStock(object, &name)) return;
        } else if (!DescribePrice(object, &name)) {
            object->WriteNameInto(&name);
        }
        cRZString text;
        if (isNamed && !namesEverything) {
            text = *name.AsInterface();
        } else {
            text.Sprintf("%s [%d]", name.ToChar(), static_cast<int16_t>(object->GetObjectId()));
        }

        uint32_t icon = 0;
        const int16_t type = DefinitionTypeOf(object);
        const bool withFlats = IsLotWithFlats(As<cITSGameStateController>(TSGlobals()->GetGameStateController())->CurrentLot());
        switch (type) {
        case kPlant:
        case kOrchardTree: icon = DescribePlant(object, type == kOrchardTree, &text); break;
        case kHotelRoomDoor:
        case kApartmentDoor:
            if (withFlats) {
                DescribeResident(object, &text);
            } else {
                text.mString.clear();
            }
            break;
        }
        ShowName(*text.AsInterface(), point, icon);
    }
    mNamedObject = named;
}

// ---- where the mouse is ----

// 0x68c4c1
bool cTSUserToolStandardAction::PickLotSurface(int32_t x, int32_t y, WorldPoint *point)
{
    if (!PickSurfaceOrWall(x, y, &point->x)) return false;
    const WorldTile tile = TileAt(*point);
    return worldsvc::GetWorldDB()->IsInside(&tile);
}

// 0x68c487
bool cTSUserToolStandardAction::PickLotGround(int32_t x, int32_t y, WorldPoint *point)
{
    if (!PickLotSurface(x, y, point)) return false;
    const WorldTile tile = TileAt(*point);
    return !worldheights::AnyCornerAboveGround(&tile);
}

// ---- the sims ----

// 0x68d9e1
bool cTSUserToolStandardAction::HasInteractions(Object *object, bool shiftHeld)
{
    if (object != mHoveredObject || shiftHeld != mShiftHeld) {
        mSelectedPerson = SelectedPerson();
        if (!mSelectedPerson) return false;
        mHoveredObject = object;
        mShiftHeld = shiftHeld;
        auto *const bridge = static_cast<cITSUIBridge *>(TSGlobals()->GetUIBridge());
        mHasInteractions = bridge->HasInteractions(As<cITSPerson>(mSelectedPerson), As<cITSObject>(object));
    }
    return mHasInteractions;
}

// 0x68db5b
bool cTSUserToolStandardAction::CanUseOpenAir(Person *person, bool /*shiftHeld*/)
{
    if (!person) person = SelectedPerson();
    if (!person) return false;
    Object *const sim = person->GetSimObject();
    const uint32_t id = sim->GetObjectId();
    return sim->GetTreeSim()->CallTree(sim->GetTreeOwner(), id, kCanUseOpenAirTree, id, 3, nullptr, 0, 0) != 0;
}

// 0x68c265
bool cTSUserToolStandardAction::GoHere(const WorldPoint *point, Object **marker)
{
    ifaces::GscObjectTable *const objects = ObjectTable();
    const cRZAutoRefCount<Person> person(SelectedPerson());
    if (!person) return false;

    const WorldTile tile = TileAt(*point);
    uint8_t flags = 0;
    if (ObjectPlacement::IsDeckFoundationInsideCurvedPool(point)) {
        flags = kMarkerInPool;
    } else if (IsOpenAirTile(&tile)) {
        flags = kMarkerInOpenAir;
    } else if (worldheights::IsPointInLotRoadZone(point, kLotRoad) || worldheights::IsPointInLotRoadZone(point, kLotEdgeRoad)) {
        flags = kMarkerOnRoad;
    }
    const int16_t id = CreateMarker(flags);
    auto *const made = static_cast<Object *>(objects->FindObject(id));
    if (!made) return false;
    const uint32_t guid = GuidOf(made);

    WorldPoint clear;
    gohere::PushClearOfObjects(&clear, person->GetSimObject(), point, kObjectMargin, false, true);
    WorldPoint place;
    gohere::PushClearOfWalls(&place, person.Get(), &clear, kWallMargin);
    ObjectPlacement::SnapState errors;
    if (!ObjectPlacement::ValidatePosition(made, &place.x, 0.0f, 0.0f, 0, &errors)) {
        objects->DeleteObject(static_cast<uint16_t>(id));
        return false;
    }
    made->SetPosition(&place.x, 0, 1);
    if (marker) {
        *marker = made;
        return true;
    }
    SendObjectClicked(made, nullptr);
    // The click may have used the marker up.
    auto *const left = static_cast<Object *>(objects->FindObject(id));
    if (left && GuidOf(left) == guid) person->SetTemporaryObject(left->GetObjectId());
    return true;
}

// ---- the clicks ----

// 0x68c624
uint32_t cTSUserToolStandardAction::OnMouseEvent(uint32_t flags, uint32_t eventType, const int32_t *pos, uint32_t /*modifiers*/)
{
    const bool shiftHeld = (flags & kShiftKey) != 0;
    switch (eventType) {
    case kMouseMoved:
    case kMouseDragged:
        mMousePos[0] = pos[0];
        mMousePos[1] = pos[1];
        if (static_cast<uint16_t>(flags) == 0) UpdateCursor(pos, shiftHeld);
        return 1;
    case kMouseDown: break;
    default: return 0;
    }

    RemoveAllTooltips();
    float point[3] = {};
    if (nTSSG::cIObject *const picked = PickObject(pos[0], pos[1], false, point, nullptr)) {
        ClickObject(picked, pos, point, shiftHeld);
        return 1;
    }
    WorldPoint surface = {-1.0f, -1.0f, 0};
    if (PickLotSurface(pos[0], pos[1], &surface)) {
        ClickGround(surface);
    } else {
        VisitLotAt(pos);
    }
    return 1;
}

void cTSUserToolStandardAction::ClickObject(nTSSG::cIObject *picked, const int32_t *pos, const float *point, bool shiftHeld)
{
    Object *const object = picked->NearestPart(point);
    SetAskedWithShiftOnParts(object, shiftHeld);
    // Stairs are walked on like the ground.
    const bool isStairs =
        object->ObjectKind() == kModularStairs && object->GetAttribute(kPlacementTypeAttribute) != kPlacementTypeA7;
    WorldPoint ground = {-1.0f, -1.0f, 0};
    const bool onGround = isStairs && PickLotGround(pos[0], pos[1], &ground);

    if (HasInteractions(object, shiftHeld)) {
        Object *marker = nullptr;
        if (onGround && GoHere(&ground, &marker)) {
            ClickWithMarker(object, marker);
        } else {
            SendObjectClicked(object, nullptr);
        }
        return;
    }
    if (isStairs) {
        if (onGround && !GoHere(&ground, nullptr)) mTooltipShown = false;
        return;
    }
    Person *const person = SelectedPerson();
    cRZAutoRefCount<cIGZString> text;
    if (GetNothingToDoText(person && person->GetSimObject() == object, text.AsOut())) {
        RemoveAllTooltips();
        const float where[3] = {point[0], point[1], point[2]};
        ShowTooltipAt(text.Get(), where, kTooltipDuration, kTooltipStyle, nullptr, 0);
        mTooltipShown = false;
    }
}

void cTSUserToolStandardAction::ClickWithMarker(Object *object, Object *marker)
{
    const uint32_t guid = GuidOf(marker);
    const auto id = static_cast<int16_t>(marker->GetObjectId());
    const cRZAutoRefCount<Person> person(SelectedPerson());
    SendObjectClicked(object, marker);
    // The click may have used the marker up.
    Object *const left = FindObject(id);
    if (left && GuidOf(left) == guid) person->SetTemporaryObject(left->GetObjectId());
}

void cTSUserToolStandardAction::ClickGround(WorldPoint point)
{
    // In a pool, and in the open air, the surface is that of the level below.
    const WorldPoint below = {point.x, point.y, point.level - 1};
    const WorldTile tile = TileAt(below);
    if (ObjectPlacement::IsDeckFoundationInsideCurvedPool(&below) || IsOpenAirTile(&tile)) --point.level;
    if (!GoHere(&point, nullptr)) mTooltipShown = false;
}
