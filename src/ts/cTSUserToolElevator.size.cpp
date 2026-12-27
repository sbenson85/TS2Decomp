// The elevator tool (src/ts/cTSUserToolElevator.h). Built for size, as the original is.
#include "ts/cTSUserToolElevator.h"

#include "game/vtable.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/cTSObject.h"
#include "rz/RZMessageServer.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/cRZMessage2Standard.h"
#include "sg/RoofFaces.h" // GetCachedLevelService
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/SgSystemService.h"
#include "sg/cITSSGSystem.h"
#include "sg/cObject.h"
#include "sg/cObjectModule.h"
#include "sg/cSceneManager.h"
#include "sg/cShapeRefNode.h"
#include "ts/CornerObjectWalls.h"
#include "ts/ObjectParts.h"
#include "ts/ObjectPlacementPermissions.h"
#include "ts/UndoRecords.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "world/ObjectPlacementRules.h"
#include "world/ObjectPlacementValidate.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/WorldTileRects.h"
#include "world/cPartitionManager.h"

using Object = ifaces::cTSObject;
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIShapeRefNode;
using nTSWorld::cIWorldDB;
using nTSWorld::WorldPoint;
using nTSWorld::WorldTile;
using objectparts::PartRef;
using ObjectPlacement::ObjectTraits;
using ObjectPlacement::TileEdgeSegmentSet;
using worldstructure::WallSegment;

namespace {

constexpr uint32_t kElevatorsChangedMessage = 0x90abebd5;
constexpr uint32_t kChooseToolMessage = 0xac4dffc4; // data 1: the tool's class id

constexpr uint32_t kShapeRefNodeClass = 0x65245517;
constexpr uint32_t kAllLayers = 0xffffffff;
constexpr char kMarkerModel[] = "elevatorPlacementMarker";
constexpr char kMarkerWithDoorsModel[] = "elevatorPlacementMarkerDoors";
constexpr float kMarkerHeight = 3.1f; // over the elevator's floor

constexpr uint32_t kElevatorWallId = 300;
constexpr int kElevatorTiles = 4;
constexpr int32_t kOnTopOnly = 2; // GetRugMaterialKind of an elevator

nTSSG::cITSSGSystem *SceneSystem() { return static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService()); }
nTSSG::cISceneManager *LevelService() { return static_cast<nTSSG::cISceneManager *>(nTSSG::GetCachedLevelService()); }

// The walls the elevator has with the facing at the position.
void ListWalls(Object *elevator, int32_t facing, const float *position, TileEdgeSegmentSet *walls)
{
    cornerwalls::ListWallsOf(elevator, &facing, position, walls);
}

// An object that brings its own walls stands on the tile: another elevator.
bool HasElevator(const WorldTile &tile, cIWorldDB *world) { return cornerwalls::HasObjectWithWalls(&tile, world); }

WorldTile AsTile(const worldmath::TileQuadrant &quarter)
{
    return {quarter.x, quarter.y, quarter.level, static_cast<int8_t>(quarter.quadrant)};
}

// Elevators stand on both sides of the wall.
bool IsShared(const WallSegment &wall, cIWorldDB *world)
{
    worldmath::TileQuadrant side{};
    worldmath::TileQuadrant otherSide{};
    worldrect::SegmentToQuadrants(&side, &wall.from.x);
    worldrect::ReversedSegmentToQuadrants(&otherSide, &wall.from.x);
    return HasElevator(AsTile(side), world) && HasElevator(AsTile(otherSide), world);
}

} // namespace

// 0x69ffc9
cTSUserToolElevator::cTSUserToolElevator() { mMessageIds.insert(kElevatorsChangedMessage); }

// 0x6a004f
cTSUserToolElevator::~cTSUserToolElevator() noexcept = default;

// 0x6a06ef
cIGZUnknown *__cdecl cTSUserToolElevator::Create() { return new cTSUserToolElevator; }

// 0x6a0488
bool cTSUserToolElevator::UnidentifiedSlot3(uint32_t message)
{
    if (cTSUserToolObject::UnidentifiedSlot3(message)) return true;
    if (!message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> heard;
    if (!reinterpret_cast<cIGZMessage2 *>(message)->QueryInterface(cIGZMessage2Standard::kIid, heard.AsPPVoid())) return false;
    if (heard->GetType() == kElevatorsChangedMessage && mMarkerRoot) {
        ClearMarkers();
        AddMarkers();
    }
    return false;
}

// 0x6a08b5
bool cTSUserToolElevator::Shutdown()
{
    mMarkerRoot = nullptr;
    return cTSUserToolObject::Shutdown();
}

// 0x6a0724
uint32_t cTSUserToolElevator::UnidentifiedSlot15() { return kClassId; }

// 0x6a00b0
void cTSUserToolElevator::OnActivateTool()
{
    cTSUserToolObject::OnActivateTool();
    GZCOM()->GetClassObject(kShapeRefNodeClass, cIShapeRefNode::kIid, mMarkerRoot.AsPPVoid());
    nGZSceneGraph::SetNodeTag(mMarkerRoot.Get(), "placementMarkerRoot");
    LevelService()->AddNode(mMarkerRoot.Get());
    AddMarkers();
}

// 0x6a044f
void cTSUserToolElevator::OnDeactivateTool()
{
    cTSUserToolObject::OnDeactivateTool();
    ClearMarkers();
    if (!mMarkerRoot) return;
    LevelService()->RemoveNode(mMarkerRoot.Get());
    mMarkerRoot = nullptr;
}

// ---- the markers ----

// 0x6a02a5
void cTSUserToolElevator::AddMarkers()
{
    auto *const module = static_cast<nTSSG::cIObjectModule *>(SceneSystem()->GetUnidentifiedC0());
    if (!module) return;
    nTSSG::cObjectModule::NodeVector models;
    module->GetNodes(&models);
    for (const nTSSG::cObjectModule::NodeRef &node : models) {
        auto *const model = As<nTSSG::cIObject>(node.p);
        if (!model) continue;
        Object *const object = model->GetOwner();
        if (!object || !ObjectTraits::IsPlacementType76(object) || !object->IsAvailable() || !model->GetParent()) continue;

        cRZAutoRefCount<cIShapeRefNode> marker;
        const bool hasDoors = object->GetFootprintTileCount() > 0;
        if (!CreateMarker(hasDoors ? kMarkerWithDoorsModel : kMarkerModel, marker.AsOut())) continue;
        nGZSceneGraph::cRigidTransform place = model->GetWorldTransform();
        place.Translation()[2] += kMarkerHeight;
        marker->SetTransform(&place);
        if (mMarkerRoot) mMarkerRoot->AddChild(marker.Get());
    }
}

// 0x6a085f
void cTSUserToolElevator::ClearMarkers()
{
    if (!mMarkerRoot) return;
    while (mMarkerRoot->HasChildren()) mMarkerRoot->RemoveChild(mMarkerRoot->GetChildren().mCurrent);
}

// 0x6a072a
bool __cdecl cTSUserToolElevator::CreateMarker(const char *modelName, cIShapeRefNode **marker)
{
    cRZAutoRefCount<cICompositionTreeNode> model;
    SceneSystem()->FindModel(modelName, nullptr, nullptr, cICompositionTreeNode::kIid, model.AsPPVoid(), nullptr);
    const cRZAutoRefCount<nGZSceneGraph::cIRenderableNode> shape(
        static_cast<nGZSceneGraph::cIRenderableNode *>(nGZSceneGraph::ShapeRefOfNodeOrSubtree(model.Get())));
    if (!shape) return false;

    shape->GetParent()->RemoveChild(shape.Get());
    shape->RemoveLayerBits(kAllLayers);
    shape->AddLayer("WhiteAmbient");
    void *shapeRef = nullptr;
    if (!shape->QueryInterface(cIShapeRefNode::kIid, &shapeRef)) return false;
    *marker = static_cast<cIShapeRefNode *>(shapeRef);
    return true;
}

// ---- taking and placing ----

// 0x6a07fe
bool cTSUserToolElevator::CanPickUp(nTSSG::cIObject *model)
{
    Object *const object = model->GetOwner();
    if (!object || !ObjectTraits::IsPlacementType76(object)) return false;
    mSnapState.Reset();
    return placementrules::CanDeleteObject(object, &mSnapState) && !mAptToolsDisabled;
}

// 0x6a0960
bool cTSUserToolElevator::PickUpObjectAt(int32_t x, int32_t y)
{
    if (!cTSUserToolObject::PickUpObjectAt(x, y)) return false;
    if (mFoundationUndoable) mFoundationUndoable->Commit();
    if (!HasActivePlacement()) return true;

    Object *const object = ActiveObject();
    WorldPoint position;
    object->GetDefinitionKey(&position);
    TileEdgeSegmentSet walls;
    ListWalls(object, object->GetFacingNotch(), &position.x, &walls);

    // The walls that go are listed first: taking them down changes what stands on the tiles.
    cIWorldDB *const world = worldsvc::GetWorldDB();
    TileEdgeSegmentSet ownWalls;
    for (const WallSegment &wall : walls) {
        if (!IsShared(wall, world)) ownWalls.insert(wall);
    }
    for (const WallSegment &wall : ownWalls) {
        if (mFoundationUndoable) cornerwalls::RemoveBareWall(mFoundationUndoable.Get(), &wall);
    }
    return true;
}

// 0x6a0ad4
bool cTSUserToolElevator::PlaceAt(const GroundCursorPos *position)
{
    GroundCursorPos snapped;
    SnapPosition(&snapped, position);
    Object *const object = ActiveObject();
    if (!object) return false;

    cIWorldDB *const world = worldsvc::GetWorldDB();
    if (object->ForwardsPrimitives()) AddLevelsAbove(object);
    RevertSurroundings();
    const int32_t facing = ActiveObject()->GetFacingNotch();
    const WorldPoint cursor{position->x, position->y, position->level};
    ShowModelInsideWorld(world, &cursor, object);

    if (object->IsAvailable()) object->RemoveFromContainerSlot(0, 0);
    mSnapState.Reset();
    if (placementrules::CanMoveObjectTo(object, &snapped.x, 0.0f, &mSnapState) &&
        LinesUpWithOthers(object, &snapped, world)) {
        ActiveUndoable()->PlaceAt(&snapped, 0.0f);
        BuildWalls(&snapped);
        return true;
    }
    object->RemoveFromContainerSlot(1, 0);
    ShowModelAt(object, *position, facing);
    return false;
}

// 0x6a0524
bool __cdecl cTSUserToolElevator::LinesUpWithOthers(Object *object, const GroundCursorPos *position, cIWorldDB *world)
{
    PartRef tracker;
    if (!object->QueryInterface(objectparts::kTrackerIid, tracker.AsPPVoid())) return false;
    const int32_t facing = object->GetFacingNotch();
    WorldPoint offset;
    ObjectPlacement::PartOffsetFromLead(&offset.x, tracker.Get(), &facing);
    const WorldPoint lead{position->x - offset.x, position->y - offset.y, position->level - offset.level};

    int above = 0;
    int below = 0;
    for (ifaces::ObjectTrackerHost *part = tracker->GetLeadHost(); part; part = part->GetNextHost()) {
        ObjectPlacement::PartOffsetFromLead(&offset.x, part, &facing);
        const WorldPoint partPosition{lead.x + offset.x, lead.y + offset.y, lead.level + offset.level};
        WorldTile tile{};
        worldmath::PositionToTile(&tile.x, &partPosition.x);
        if (!worldobjects::HasTileCorners(part->GetMainObject())) continue;
        if (HasElevator({tile.x, tile.y, tile.level + 1}, world)) ++above;
        if (HasElevator({tile.x, tile.y, tile.level - 1}, world)) ++below;
    }
    const bool fitsAbove = above == kElevatorTiles || above == 0;
    const bool fitsBelow = below == kElevatorTiles || (below == 0 && !NeedsElevatorBelow(object));
    return fitsAbove && fitsBelow;
}

// 0x6a084b
bool __cdecl cTSUserToolElevator::NeedsElevatorBelow(Object *object) { return object->GetRugMaterialKind() == kOnTopOnly; }

// 0x6a0cba
void cTSUserToolElevator::BuildWalls(const GroundCursorPos *position)
{
    if (!HasActivePlacement()) return;
    Object *const object = ActiveObject();
    TileEdgeSegmentSet walls;
    ListWalls(object, object->GetFacingNotch(), &position->x, &walls);
    nTSWorld::cIPartitionManager *const partitions = worldsvc::GetWorldDB()->GetPartitions();
    for (const WallSegment &wall : walls) {
        if (partitions && !partitions->HasBareSegment(&wall)) mWallUndoable->BuildWall(&wall, &kElevatorWallId);
    }
}

// ---- other tools ----

// 0x6a0511
bool cTSUserToolElevator::IsFireplaceOrElevator(Object *object) { return !ObjectTraits::IsPlacementType76(object); }

// 0x69bca2
void cTSUserToolElevator::ChangeToFireplaceOrElevatorTool(Object *)
{
    OnDeactivateTool();
    PostObjectToolChosen();
}

// 0x69ec5e
void __cdecl cTSUserToolElevator::PostObjectToolChosen()
{
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(kChooseToolMessage);
    message->SetData1(cTSUserToolObject::kClassId);
    message->SetData2(0);
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(message.Get(), false);
}

// ---- the undo records ----

// 0x140fe0 (folded): the walls stay in the record until the elevator's own is pushed.
void cTSUserToolElevator::CommitFoundationUndoable() {}

// 0x6a08cd
void cTSUserToolElevator::PushObjectUndoable(cITSUserToolUndoable *undoable)
{
    const cRZAutoRefCount<cITSUserToolUndoable> held(undoable);
    UserToolBuyBuildHelpers::AddPreChild(static_cast<cTSUserToolUndoable *>(undoable), mFoundationUndoable.Get());
    PushUndoable(undoable);
    undorecords::Renew(mFoundationUndoable, mUndoManager);
}
