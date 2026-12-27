// cTSUserToolObject (src/ts/cTSUserToolObject.h): moving and turning the object in hand, where on the lot it goes, and the
// places of its icons. Built for size, as the original is.
#include "ts/cTSUserToolObject.h"

#include "compgeom/CompGeom.h"
#include "compgeom/Frames.h"
#include "ifaces/cTSObject.h"
#include "misc/ClassesRound3.h" // tRoofObject
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SgSystemService.h"
#include "sg/cFenceManager.h"
#include "sg/cITSSGSystem.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cObject.h"
#include "sg/cSceneManager.h"
#include "ts/ObjectParts.h"
#include "ts/ObjectPlacementPermissions.h"
#include "ts/ObjectToolQueries.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cTSObjectFootprint.h"
#include "ui/cTSMainToolbar.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldLotQueries.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldService.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"
#include "world/cPartitionManager.h"
#include "world/cWorldPool.h"
#include "world/cWorldRoof.h"

#include <cmath>

using Object = ifaces::cTSObject;
using nTSWorld::cIWorldDB;
using nTSWorld::LayerVertex;
using nTSWorld::WorldPoint;
using nTSWorld::WorldTile;
using objectparts::PartRef;

namespace {

constexpr float kHalfPi = 1.5707964f;
constexpr float kPi = 3.1415927f;
constexpr float kTwoPi = 6.2831855f;
constexpr int32_t kQuarterTurns = 4;
constexpr int32_t kFacings = 8;

constexpr int32_t kRoofView = 3; // cITSMainToolbar::View

constexpr uint32_t kNotOnRoofFlags = 0x5f; // of GetPlacementFlags: what must stand on, at or in something else
constexpr int32_t kTilesKind = 0x13;       // floor tiles and rugs; at 0x681b41 the cursor goes to their slots
constexpr int32_t kFirstOutOfBounds = 2;   // the snap error of a place the apartment does not have

// How far from the lot's edge the pirate ship lies: 12 tiles, and the middle of one.
constexpr float kShoreDistance = 12.0f;
constexpr uint32_t kShoreZone = 4; // IsPointInLotRoadZone's 12 to 20 tiles

constexpr float kDeckHeight = 0.75f;
constexpr float kOffLot = -1.0f; // MovePlacementIcons takes the icons there out of the scene

cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }
nTSSG::cITSSGSystem *SceneSystem() { return static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService()); }

int32_t WrapFacing(int32_t facing) { return facing & (kFacings - 1); }

// The facing, a quarter turn's, of an object that looks along the direction.
int32_t FacingAlong(float x, float y)
{
    const auto angle = static_cast<float>(std::atan2(static_cast<double>(y), static_cast<double>(x)));
    const float quarters = (angle - kHalfPi) / kTwoPi * 4.0f;
    return (static_cast<int32_t>(std::nearbyint(quarters)) & (kQuarterTurns - 1)) * 2;
}

bool IsSamePlace(const GroundCursorPos &a, const GroundCursorPos &b)
{
    return a.level == b.level && nGZCompGeom::NearlyEqual(a.x, b.x) && nGZCompGeom::NearlyEqual(a.y, b.y);
}

const WorldPoint &AsWorldPoint(const GroundCursorPos &position) { return reinterpret_cast<const WorldPoint &>(position); }

// The middles of the tiles, along one axis, that an extent of the footprint of an object at `position` touches: from
// `first` on, a tile apart, up to before `end`. They keep the position's own place in its tile.
struct TileSpan {
    float first, end;
    TileSpan(float position, float low, float high)
    {
        const float inTile = position - std::floor(position) - 0.5f;
        first = std::floor(low - inTile) + 0.5f + inTile;
        end = std::ceil(high - inTile) + 0.5f + inTile;
    }
};

} // namespace

// ---- with the mouse ----

// 0x67d349
void cTSUserToolObject::OnCursorMoved(const GroundCursorPos *position, bool force)
{
    mPosition = *position;
    GroundCursorPos snapped;
    SnapPosition(&snapped, &mPosition);
    const bool moved = force || !IsSamePlace(snapped, mSnappedPosition);
    mSnappedPosition = snapped;
    UpdateGrabOffset();
    if (!HasActivePlacement() || !moved) return;

    const bool valid = PlaceAt(&mPosition);
    if (valid) {
        SnapPosition(&snapped, &mPosition);
        UpdatePlacementIcons(&snapped);
        if (!IsSamePlace(snapped, mLastDoorPosition) && IsDoorOrWindow(ActiveObject())) {
            PlayToolSound(ts2_rva_10de5f8);
            mLastDoorPosition = snapped;
        }
    } else {
        UpdatePlacementIcons(&mPosition);
    }
    SetPlacementValid(valid);
}

// 0x67f496
GroundCursorPos *cTSUserToolObject::SnapPosition(GroundCursorPos *out, const GroundCursorPos *in)
{
    if (!Toolbar()->SnapsObjectsToGrid()) {
        *out = *in;
        return out;
    }
    Object *const object = ActiveObject();
    if (object && Toolbar()->UnidentifiedAD() && object->AllowsQuarterTilePlacement()) {
        worldmath::SnapToQuarters(&out->x, &in->x);
    } else {
        worldmath::PositionToTileCentre(&out->x, &in->x);
    }
    return out;
}

// 0x67d1bd
void cTSUserToolObject::UnidentifiedSlot58(GroundCursorPos *pos)
{
    if (!HasActivePlacement()) return;
    float ground[3];
    worldmath::WithGroundHeight(ground, &pos->x);
    mCameraNotch = FacingAlong(ground[0] - mPosition.x, ground[1] - mPosition.y);

    Object *const object = ActiveObject();
    const uint16_t before = object ? object->GetAttribute(kFacingAttribute) : 0;
    RotateTo(&mCameraNotch);
    if (object && object->GetAttribute(kFacingAttribute) != before) PlayToolSound(ts2_rva_10de5e0);
    ShowWhetherValid(object);
}

void cTSUserToolObject::ShowWhetherValid(Object *object)
{
    const bool valid = placementrules::CanLeaveObject(object, nullptr);
    if (valid) {
        GroundCursorPos snapped;
        SnapPosition(&snapped, &mPosition);
        UpdatePlacementIcons(&snapped);
    } else {
        UpdatePlacementIcons(&mPosition);
    }
    SetPlacementValid(valid);
}

// ---- turning it ----

// 0x681513
bool cTSUserToolObject::RotateTo(const int32_t *facing)
{
    Object *const object = ActiveObject();
    if (!object) return false;

    int32_t notch = WrapFacing(object->GetMasterDefinitionField3D() + *facing);
    const bool turned = ActiveUndoable()->TurnObject(&notch);
    if (mWorldDB->IsInWorldPoint(&AsWorldPoint(mPosition))) {
        // What stands in a slot stays there, unless it is made for that.
        const uint32_t placement = object->GetAttribute(kPlacementAttribute);
        if (!object->GetLinkedObject() || (placement & kStandsInSlots)) PlaceAt(&mPosition);
    }
    return turned;
}

// 0x682893
bool cTSUserToolObject::RotateBy(int32_t notches)
{
    if (!HasActivePlacement()) return false;
    const int32_t facing = WrapFacing(ActiveObject()->GetFacingNotch() + notches);
    if (!RotateTo(&facing)) return false;
    PlayToolSound(ts2_rva_10de5e0);
    return true;
}

// 0x680d8b
bool cTSUserToolObject::FaceCamera()
{
    auto *const scene = static_cast<nTSSG::cISceneManager *>(SceneSystem()->GetSceneManager());
    if (!scene) return false;
    nGZSceneGraph::cIViewerRefNode *const camera = scene->GetViewer();
    if (!camera) return false;

    nGZSceneGraph::cRigidTransform view;
    nGZCompGeom::FrameMath frame{};
    frame.mFlags = 1;
    frame.SetRotation(camera->GetView(&view, 0)->Rotation());
    const nGZCompGeom::Vec3 forward{0.0f, 1.0f, 0.0f};
    nGZCompGeom::Vec3 looks;
    frame.VectorTo(&looks, &forward);

    mCameraNotch = FacingAlong(-looks.x, -looks.y);
    const int32_t facing = mCameraNotch;
    return RotateTo(&facing);
}

// ---- putting it down ----

// 0x6815d7
bool cTSUserToolObject::PlaceAt(const GroundCursorPos *position)
{
    GroundCursorPos snapped;
    SnapPosition(&snapped, position);
    Object *object = ActiveObject();
    if (!object) return false;

    if (IsRefusedInApartment(object, snapped)) {
        object->RemoveFromContainerSlot(1, 0);
        if (mModel) ShowModelAt(object, *position, ActiveObject()->GetFacingNotch());
        mSnapState.Add(ObjectPlacement::SnapErrorReport(kFirstOutOfBounds, ObjectPlacement::kOnGround,
                                                        reinterpret_cast<const ObjectPlacement::Vec3 &>(*position)));
        return false;
    }

    // What it held up is no longer held.
    cIWorldDB *const world = worldsvc::GetWorldDB();
    if (object->IsKind5Object()) {
        WorldPoint was;
        object->GetDefinitionKey(&was);
        if (world->IsInWorldPoint(&was) && ActiveUndoable()) ActiveUndoable()->PostSupportChange(false);
    }

    // The facing and the place that suit the object.
    if (static_cast<uint8_t>(object->HasPlacementQuadFlags()) &&
        object->GetAttribute(kPlacementTypeAttribute) != kFootprintRoomType) {
        TurnToValidFacing();
        object = ActiveObject();
    }
    if (object->IsAttribute28Bit6Set()) FaceRoad();
    bool ownPlace = false; // it is not where the mouse is
    if (objecttool::HasWallAlignedPart(object)) {
        KeepInsideLotEdge(&snapped);
        ownPlace = true;
        mPosition = snapped;
    }

    // The world round it.
    AddLevelsAbove(object);
    RevertSurroundings();
    if (mFoundationUndoable) mFoundationUndoable->Commit();
    if (object->GetAttribute(kPlacementTypeAttribute) == kFootprintRunType) PlaceFootprintRun(&snapped);
    if (object->GetAttribute(kPlacementTypeAttribute) == kFootprintRoomType) PlaceFootprintRoom(&snapped);
    if (object->GetAttribute(kPlacementTypeAttribute) == kPirateShipType && object->ForwardsPrimitives()) {
        FaceRoad();
        if (world) {
            if (MoveToRoad(object, &snapped)) {
                ownPlace = true;
                mPosition = snapped;
            } else {
                SnapPosition(&snapped, position);
            }
        }
        UserToolBuyBuildHelpers::EnsureLevel(this, 1);
        UserToolBuyBuildHelpers::EnsureLevel(this, 2);
    }
    const int32_t facing = ActiveObject()->GetFacingNotch();
    FitSurroundings(&snapped, &facing);
    ShowModelInsideWorld(world, &AsWorldPoint(*position), object);

    // And the object itself.
    if (SnapToPost(object, position)) return true;
    if (object->IsAvailable()) {
        const bool notifies = object->NotifiesWorldOnUnplace();
        object->RemoveFromContainerSlot(0, 0);
        if (notifies) ActiveUndoable()->PostWorldChangedMessage(kObjectChanged);
    }
    WorldTile tile;
    worldmath::PositionToTile(&tile.x, &mPosition.x);
    mSnapState.Reset();
    if (PlaceOnRoof(object, position)) return true;
    if (PutInSlotUnderCursor(object, tile) || PutOnGround(object, snapped)) {
        PlaceEndPosts();
        return true;
    }

    if (mFoundationUndoable) mFoundationUndoable->Commit();
    object->RemoveFromContainerSlot(1, 0);
    if (mModel) ShowModelAt(object, ownPlace ? snapped : *position, facing);
    return false;
}

bool cTSUserToolObject::IsRefusedInApartment(Object *object, const GroundCursorPos &position)
{
    if (!mAptToolsDisabled || IsFreeOfApartmentRules(object)) return false;
    if (mAptSubLotToolsDisabled && !placementrules::IsInListedRoom(object, &position.x, &mDisabledObjectIds, &mSnapState)) {
        return true;
    }
    return UserToolBuyBuildHelpers::IsApartmentFixture(object, mAptSubLotToolsDisabled, mAptBaseLotToolsDisabled);
}

void cTSUserToolObject::AddLevelsAbove(Object *object)
{
    if (!object->ForwardsPrimitives()) {
        if (object->IsKind5Object()) UserToolBuyBuildHelpers::EnsureLevel(this, mPosition.level + 1);
        return;
    }
    for (PartRef part = objectparts::LeadPart(object); part; part = part->GetNextHost()) {
        if (!part->GetMainObject()->IsKind5Object()) continue;
        UserToolBuyBuildHelpers::EnsureLevel(this, part->GetAltLevel() + mPosition.level + 1);
    }
}

bool cTSUserToolObject::MoveToRoad(Object *ship, GroundCursorPos *position)
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    switch (ship->GetFacingNotch()) {
    case 0: position->y = static_cast<float>(world->GetMaxY()) - kShoreDistance - 0.5f; break;
    case 2: position->x = kShoreDistance + 1.5f; break;
    case 4: position->y = kShoreDistance + 1.5f; break;
    case 6: position->x = static_cast<float>(world->GetMaxX()) - kShoreDistance - 0.5f; break;
    }
    return worldheights::IsPointInLotRoadZone(&AsWorldPoint(*position), kShoreZone);
}

bool cTSUserToolObject::PutInSlotUnderCursor(Object *object, const WorldTile &tile)
{
    Object *container = nullptr;
    int16_t slot = -1;
    if (!objecttool::FindSlotOnTile(&tile, mLastSlot, mLastContainerId, object, mSlotCycle, &container, &slot) ||
        !placementrules::CanPutInSlot(object, container, slot, &mSnapState)) {
        mLastSlot = -1;
        mLastContainerId = -1;
        mSlotCycle = 0;
        return false;
    }

    ActiveUndoable()->PlaceInSlot(container, slot);
    mLastSlot = slot;
    const auto containerId = static_cast<int16_t>(container->GetObjectId());
    if (mLastContainerId != containerId) mSlotCycle = 0;
    mLastContainerId = containerId;
    if (container->ObjectKind() == kTilesKind || container->UnidentifiedSlot107()) {
        WorldPoint inWorld;
        objecttool::SlotWorldPosition(&inWorld, slot, container);
        mPosition = {inWorld.x, inWorld.y, inWorld.level};
    }
    return true;
}

bool cTSUserToolObject::PutOnGround(Object *object, const GroundCursorPos &position)
{
    objecttool::RefreshTransform(object);
    if (!placementrules::CanMoveObjectTo(object, &position.x, 0.0f, &mSnapState)) return false;
    ActiveUndoable()->PlaceAt(&position, 0.0f);
    // One that changes with its place may no longer fit there.
    return !objecttool::RefreshTransform(object) || placementrules::CanMoveObjectTo(object, &position.x, 0.0f, &mSnapState);
}

// 0x681e95
bool cTSUserToolObject::SnapToPost(Object *object, const GroundCursorPos *position)
{
    if (!(object->GetAttribute(kPlacementAttribute) & kStandsOnPost)) return false;

    LayerVertex vertex;
    worldmath::RoundPositionDown(&vertex.x, &position->x);
    nTSWorld::cIPartitionManager *const partitions = worldsvc::GetWorldDB()->GetPartitions();
    nTSSG::cITSSGSystem *const scene = SceneSystem();
    auto *const fences = scene ? static_cast<nTSSG::cIFenceManager *>(scene->GetFenceManager()) : nullptr;
    if (fences && fences->HasPost(&vertex)) return false;
    if (objecttool::WallEndsAt(&vertex.x) || !partitions->HasPost(&vertex)) return false;

    const uint32_t post = partitions->GetPostId(&vertex);
    const float height = worldcatalog::FenceRegionHeight(&post);
    if (worldcatalog::FenceDividesRoomKind1(&post) || !(height > 0.0f)) return false;

    if (auto *const there = static_cast<Object *>(worldobjects::ObjectAtVertex(&vertex))) {
        return there->GetObjectId() == object->GetObjectId();
    }
    const GroundCursorPos top{vertex.x, vertex.y, vertex.level};
    ActiveUndoable()->PlaceAt(&top, height);
    return true;
}

// 0x682095
bool cTSUserToolObject::PlaceOnRoof(Object *object, const GroundCursorPos *position)
{
    Object *const held = ActiveUndoable()->mObject.Get();
    const uint32_t placement = held->GetAttribute(kPlacementAttribute);
    if ((object->GetPlacementFlags() & kNotOnRoofFlags) || object->ForwardsPrimitives() || !(placement & kStandsOnGround)) {
        return false;
    }
    if (mPickedRoofId == -1 || Toolbar()->View() != kRoofView) {
        MarkOnRoof(held, false);
        return false;
    }

    auto *const roofs = static_cast<nTSWorld::cIWorldRoof *>(static_cast<cIWorldDB *>(::GetWorldDB())->GetRoofs());
    GroundCursorPos spot;
    worldmath::PositionToTileCentre(&spot.x, &position->x);
    if (const auto *const roof = roofs->GetRoof(mPickedRoofId)) spot.level = roof->mLevel;

    // The tile's centre, or the first place round it that is on the ridge.
    static constexpr struct {
        float x, y;
    } kSteps[] = {{0.0f, 0.0f}, {0.0f, -0.5f}, {-0.5f, 0.0f}, {0.0f, 0.5f},  {0.5f, 0.0f},
                  {0.5f, 0.5f}, {-0.5f, -0.5f}, {0.5f, -0.5f}, {-0.5f, 0.5f}};
    for (const auto &step : kSteps) {
        if (!roofs->RidgeEdgesAt(mPickedRoofId, spot.x + step.x, spot.y + step.y, spot.level)) continue;
        spot.x += step.x;
        spot.y += step.y;
        break;
    }

    const float roofHeight = roofs->RoofHeightAt(mPickedRoofId, spot.x, spot.y, spot.level, true);
    const float height = roofHeight - static_cast<float>(worldheights::GroundHeightAt(&AsWorldPoint(spot)));
    MarkOnRoof(held, true);
    if (!placementrules::CanMoveObjectTo(object, &spot.x, height, nullptr)) return false;
    ActiveUndoable()->PlaceAt(&spot, height);
    return true;
}

// 0x67ee95
void cTSUserToolObject::MarkOnRoof(Object *object, bool on)
{
    const auto slots = static_cast<int32_t>(object->GetSlotCount());
    for (int32_t slot = 0; slot < slots; ++slot) {
        if (Object *const inSlot = object->GetSlotObject(slot)) MarkOnRoof(inSlot, on);
    }
    const uint32_t state = object->GetAttribute(kStateAttribute);
    object->SetAttribute(kStateAttribute, on ? state | kOnRoof : state & ~kOnRoof);
}

// 0x67a9b6
void cTSUserToolObject::CommitFoundationUndoable()
{
    if (mFoundationUndoable) mFoundationUndoable->Commit();
}

// ---- its looks ----

void cTSUserToolObject::HideModel()
{
    if (!mModel) return;
    if (nGZSceneGraph::cICompositionTreeNode *const parent = mModel->GetParent()) parent->RemoveChild(mModel.Get());
}

void cTSUserToolObject::ShowModelAt(Object *object, const GroundCursorPos &position, int32_t facing)
{
    if (!mModel->GetParent()) static_cast<nTSSG::cISceneManager *>(nTSSG::GetCachedSceneManager())->AddNode(mModel.Get());
    float point[3];
    worldheights::ObjectPositionAt(point, object, &position.x, &facing);
    mModel->SetTranslation(point);
}

// 0x67f31a
void cTSUserToolObject::SetPlacementValid(bool valid)
{
    objecttool::SetModelValid(mModel.Get(), valid);
    ShowPlacementIcons(valid ? PlacementIcons::kGood : PlacementIcons::kBad);
}

// 0x67aece
void cTSUserToolObject::CreatePlacementIcons()
{
    if (!ActiveUndoable()) return;
    const cRZAutoRefCount<Object> object(ActiveObject());
    if (object->ForwardsPrimitives()) {
        for (PartRef part = objectparts::LeadPart(object.Get()); part; part = part->GetNextHost()) AddPlacementIcons();
    } else if (object->UnidentifiedSlot107()) {
        float origin[3] = {};
        int32_t facing = 0;
        const FootprintCache footprint = *static_cast<const FootprintCache *>(object->GetFootprintRects(origin, &facing));
        const TileSpan columns(0.0f, footprint.mMinX, footprint.mMaxX);
        const TileSpan rows(0.0f, footprint.mMinY, footprint.mMaxY);
        for (float x = columns.first; x < columns.end; x += 1.0f) {
            for (float y = rows.first; y < rows.end; y += 1.0f) AddPlacementIcons();
        }
    } else {
        AddPlacementIcons();
    }
}

// 0x67d8a4
void cTSUserToolObject::UpdatePlacementIcons(const GroundCursorPos *position)
{
    if (!mUndoable) return;
    const cRZAutoRefCount<Object> object(ActiveObject());
    if (!object) return;

    if (object->GetAttribute(kPlacementAttribute) & kStandsOnPost) { // the post shows where it goes
        for (uint32_t icon = 0; icon < PlacementIcons::kIconCount; ++icon) {
            const cRZAutoRefCount<nGZSceneGraph::cIRenderableNode> node(IconNode(0, icon));
            if (!node) continue;
            const cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> parent(node->GetParent());
            if (parent) parent->RemoveChild(node.Get());
        }
        return;
    }

    int32_t facing = object->GetFacingNotch();
    const int32_t notch = WrapFacing(object->GetMasterDefinitionField3D() + facing);
    const double halfAngle = static_cast<float>(notch) * kPi * 0.25f * 0.5f;
    const float rotation[4] = {0.0f, 0.0f, static_cast<float>(std::sin(halfAngle)), static_cast<float>(std::cos(halfAngle))};

    // They lie on what is over the ground: a pool's water, a deck.
    float raised = 0.0f;
    worldmath::TileQuadrant tile;
    worldmath::PositionToTileQuadrant(&tile, &position->x);
    cIWorldDB *const world = worldsvc::GetWorldDB();
    if (worldheights::IsDeckFoundationTile(&tile)) {
        raised = static_cast<nTSWorld::cIWorldPool *>(world->GetPools())->DepthAt(&position->x);
    } else if (world->IsInside(reinterpret_cast<const WorldTile *>(&tile)) && worldlot::AnyQuadrantIsDeckFoundationKind4(&tile)) {
        raised = kDeckHeight;
    }

    uint32_t pair = 0;
    if (object->ForwardsPrimitives()) {
        for (PartRef part = objectparts::LeadPart(object.Get()); part; part = part->GetNextHost()) {
            int32_t x, y, level;
            part->GetAltTilePosition(&y, &x, &level);
            const GroundCursorPos at{static_cast<float>(x) + position->x, static_cast<float>(y) + position->y,
                                     level + position->level};
            float point[3] = {at.x, at.y, objecttool::HighestCornerAround(at.x, at.y, at.level) + raised};
            if (at.level != 0) {
                worldmath::TileQuadrant under;
                worldmath::PositionToTileQuadrant(&under, &at.x);
                if (!worldstructure::StructureNear(reinterpret_cast<const WorldTile *>(&under), nullptr)) point[0] = kOffLot;
            }
            MovePlacementIcons(pair++, point, rotation);
        }
    } else if (object->UnidentifiedSlot107()) {
        GroundCursorPos at = *position;
        const FootprintCache footprint = *static_cast<const FootprintCache *>(object->GetFootprintRects(&at, &facing));
        const TileSpan columns(position->x, footprint.mMinX, footprint.mMaxX);
        const TileSpan rows(position->y, footprint.mMinY, footprint.mMaxY);
        const bool isOffLot = position->x == kOffLot && position->y == kOffLot;
        for (float x = columns.first; x < columns.end; x += 1.0f) {
            for (float y = rows.first; y < rows.end; y += 1.0f) {
                float point[3] = {isOffLot ? kOffLot : x, isOffLot ? kOffLot : y, 0.0f};
                point[2] = objecttool::HighestCornerAround(point[0], point[1], position->level) + raised;
                MovePlacementIcons(pair++, point, rotation);
            }
        }
    } else {
        float point[3];
        worldmath::WithGroundHeight(point, &position->x);
        point[2] += raised;
        MovePlacementIcons(pair, point, rotation);
    }
}

// ---- hook entry points ----

using Adapters = cTSUserToolObjectAdapters;
using Tool = cTSUserToolObject;

void __fastcall Adapters::UnidentifiedSlot58(Self *self, void *, GroundCursorPos *pos) { self->Tool::UnidentifiedSlot58(pos); }
void __fastcall Adapters::OnCursorMoved(Self *self, void *, const GroundCursorPos *position, bool force)
{
    self->Tool::OnCursorMoved(position, force);
}
bool __fastcall Adapters::PlaceAt(Self *self, void *, const GroundCursorPos *position) { return self->Tool::PlaceAt(position); }
bool __fastcall Adapters::SnapToPost(Self *self, void *, Object *object, const GroundCursorPos *position)
{
    return self->Tool::SnapToPost(object, position);
}
bool __fastcall Adapters::PlaceOnRoof(Self *self, void *, Object *object, const GroundCursorPos *position)
{
    return self->Tool::PlaceOnRoof(object, position);
}
bool __fastcall Adapters::RotateTo(Self *self, void *, const int32_t *facing) { return self->Tool::RotateTo(facing); }
bool __fastcall Adapters::RotateBy(Self *self, void *, int32_t notches) { return self->Tool::RotateBy(notches); }
bool __fastcall Adapters::FaceCamera(Self *self, void *) { return self->Tool::FaceCamera(); }
void __fastcall Adapters::MarkOnRoof(Self *self, void *, Object *object, bool on) { self->Tool::MarkOnRoof(object, on); }
void __fastcall Adapters::SetPlacementValid(Self *self, void *, bool valid) { self->Tool::SetPlacementValid(valid); }
void __fastcall Adapters::CreatePlacementIcons(Self *self, void *) { self->Tool::CreatePlacementIcons(); }
void __fastcall Adapters::UpdatePlacementIcons(Self *self, void *, const GroundCursorPos *position)
{
    self->Tool::UpdatePlacementIcons(position);
}
GroundCursorPos *__fastcall Adapters::SnapPosition(Self *self, void *, GroundCursorPos *out, const GroundCursorPos *in)
{
    return self->Tool::SnapPosition(out, in);
}
void __fastcall Adapters::CommitFoundationUndoable(Self *self, void *) { self->Tool::CommitFoundationUndoable(); }
