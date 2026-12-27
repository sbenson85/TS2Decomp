// cTSUserToolObject's non-virtual helpers (src/ts/cTSUserToolObject.h). Built for size, as the original is.
#include "ts/cTSUserToolObject.h"

#include "cas/cTSModelMaterialEntry.h"
#include "compgeom/Linear3.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/cTSObject.h"
#include "misc/SmallVirtuals.h" // cBranchNodesMaskBitAndIIDFilter
#include "rz/RZMessageServer.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/SgSystemService.h"
#include "sg/cITSSGSystem.h"
#include "sg/cObject.h"
#include "sg/cQueryStrategyManager.h"
#include "sg/cSceneGraphSystem.h" // cISceneNodeIterator
#include "sg/cSceneManager.h"
#include "simantics/SimGeometry.h"
#include "simantics/SnapReport.h"
#include "ts/ObjectParts.h"
#include "ts/ObjectPlacementPermissions.h"
#include "ts/ObjectToolQueries.h"
#include "ts/UndoRecords.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cTSUserToolUndoManager.h"
#include "ui/cTSWinSceneGraph.h"
#include "world/ObjectPlacementValidate.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/cWorldDB.h"

#include <cfloat>

using Object = ifaces::cTSObject;
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIRenderableNode;
using nTSWorld::WorldPoint;
using objectparts::PartRef;

namespace {

// The cursors that show which way the object is turned, by facing pair.
constexpr uint32_t kRotationCursors[] = {0x1d, 0x1c, 0x1e, 0x1f};

constexpr int16_t kModularStairsType = 0x13;

// Snap error codes.
constexpr int32_t kCannotDeleteHere = 0x93;

constexpr uint32_t kObjectPickedUpMessage = 0xac76f61e;

constexpr int32_t kFacings = 8;
constexpr int32_t kQuarterTurn = 2;
constexpr int32_t kQuarterTurns = 4;

// How far inside the lot a wall-aligned part stays: 7.5 tiles from the low edges, 6.5 from the high ones, whose last
// tile the size counts already.
constexpr float kLowEdgeMargin = 7.5f;
constexpr float kHighEdgeMargin = 6.5f;

constexpr uint32_t kVisibleFlag = 0xa;      // of a scene node
constexpr uint32_t kShapeFilterBit = 0xf;
constexpr uint32_t kShapeRefIid = 0xa516cd10;
constexpr uint32_t kAllLayers = 0xffffffff;

nTSSG::cITSSGSystem *SceneSystem() { return static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService()); }
nTSSG::cISceneManager *SceneManager() { return static_cast<nTSSG::cISceneManager *>(nTSSG::GetCachedSceneManager()); }

// A tree walk's iterators (MakeIterator44's answer), each counted.
struct NodeRange {
    nGZSceneGraph::cISceneNodeIterator *mCursor = nullptr;
    nGZSceneGraph::cISceneNodeIterator *mBegin = nullptr;
    nGZSceneGraph::cISceneNodeIterator *mEnd = nullptr;
    NodeRange() = default;
    NodeRange(const NodeRange &) = delete;
    NodeRange &operator=(const NodeRange &) = delete;
    ~NodeRange()
    {
        if (mEnd) mEnd->Release();
        if (mBegin) mBegin->Release();
        if (mCursor) mCursor->Release();
    }
};

// Closes a record (taking back what it did when `revert`) and has the manager make a fresh one in its place.
template <class T>
void RenewUndoable(cRZAutoRefCount<T> &undoable, cITSUserToolUndoManager *manager, bool revert)
{
    if (!undoable) return;
    if (revert) undoable->Commit();
    undoable->Shutdown();
    undorecords::Renew(undoable, manager);
}

// The player may sell the object; if not, the reasons are shown.
bool MayDelete(cTSUserToolObject *tool, Object *object)
{
    ObjectPlacement::SnapState errors;
    const bool sellable = objecttool::CanSell(object);
    if (!sellable) errors.Add(ObjectPlacement::SnapErrorReport(placementrules::kCannotMove, object, 0));
    if (placementrules::CanMoveObject(object, &errors) && sellable) return true;
    UserToolBuyBuildHelpers::ShowSnapErrors(tool, &errors, 1);
    return false;
}

} // namespace

// ---- what is being placed ----

// 0x67b182
cTSUserToolUndoableObject *cTSUserToolObject::ActiveUndoable() const
{
    return (mLinkedObjectActive ? mLinkedUndoable : mUndoable).Get();
}

// 0x67cb69
Object *cTSUserToolObject::ActiveObject() const
{
    cTSUserToolUndoableObject *const undoable = ActiveUndoable();
    return undoable ? undoable->mObject.Get() : nullptr;
}

// 0x67be89
bool cTSUserToolObject::HasActivePlacement() const
{
    cTSUserToolUndoableObject *const undoable = ActiveUndoable();
    return undoable && undoable->IsPlacing();
}

// 0x67eafd
void cTSUserToolObject::SetObjectGuid(uint32_t guid)
{
    mObjectGuid = guid;
    mHasDefinition = objecttool::DefinitionOf(guid) != nullptr;
    mLinkedObjectGuid = objecttool::LinkedGuidOf(mObjectGuid);
    mHasLinkedDefinition = objecttool::DefinitionOf(mLinkedObjectGuid) != nullptr;
}

// 0x67fa38
void cTSUserToolObject::SwapLinkedObject()
{
    if (!mHasDefinition || !mHasLinkedDefinition) return;
    cTSUserToolUndoableObject *const putAway = ActiveUndoable();
    mLinkedObjectActive = !mLinkedObjectActive;
    if (Object *const object = putAway->mObject.Get()) object->RemoveFromContainerSlot(1, 0);
}

// 0x67ed6b
void cTSUserToolObject::UseMaterials(cITSModelMaterialEntry *first, cITSModelMaterialEntry *second)
{
    mMaterials.clear();
    Object *const object = mUndoable ? mUndoable->mObject.Get() : nullptr;
    Object *const linked = mLinkedUndoable ? mLinkedUndoable->mObject.Get() : nullptr;
    for (Object *const shown : {object, linked}) {
        if (!shown) continue;
        shown->ApplyMaterialOverride(first);
        shown->ApplyMaterialOverride(second);
    }
    for (cITSModelMaterialEntry *const material : {first, second}) {
        if (material) mMaterials.push_back(cRZAutoRefCount<cITSModelMaterialEntry>(material));
    }
}

// ---- moving it ----

GroundCursorPos cTSUserToolObject::PartPosition(Object *object, uint32_t guid)
{
    WorldPoint position;
    objecttool::PartPosition(&position, object, guid);
    return {position.x, position.y, position.level};
}

// 0x682a4f
void cTSUserToolObject::UpdateGrabOffset()
{
    float ground[3];
    worldmath::WithGroundHeight(ground, &mPosition.x);
    int32_t groundOnScreen[2];
    mSceneGraphWin->WorldToScreen(groundOnScreen, ground);

    const float grabbed[3] = {ground[0] + mGrabOffset[0], ground[1] + mGrabOffset[1], ground[2] + mGrabOffset[2]};
    int32_t grabbedOnScreen[2];
    mSceneGraphWin->WorldToScreen(grabbedOnScreen, grabbed);
    mGrabScreenX = groundOnScreen[0] - grabbedOnScreen[0];
    mGrabScreenY = groundOnScreen[1] - grabbedOnScreen[1];
}

// 0x682a15
void cTSUserToolObject::UpdateCursor()
{
    if (!mSceneGraphWin) return;
    uint32_t cursor = mDefaultCursor;
    if (HasActivePlacement()) cursor = mCursorFacing >= 0 ? kRotationCursors[mCursorFacing] : kPlacingCursor;
    SetCursor(cursor);
}

// 0x67a351
void cTSUserToolObject::TurnToValidFacing()
{
    Object *const object = ActiveObject();
    if (!object) return;

    int32_t tile[3];
    worldmath::PositionToTile(tile, &mPosition.x);
    float centre[3];
    simgeom::TileCentre(centre, tile);
    const int32_t currentFacing = object->GetFacingNotch();
    int32_t facing = currentFacing;
    const auto findFacing = [&centre, &facing](Object *turned) {
        for (int32_t turn = 0; turn < kQuarterTurns; ++turn) {
            if (placementrules::CanPlaceObject(turned, centre, &facing, 0.0f, nullptr)) return true;
            facing = (facing + kQuarterTurn) % kFacings;
        }
        return false;
    };
    if (findFacing(object)) {
        if (facing != currentFacing) object->SetFacingAndNotify(&facing);
        return;
    }

    SwapLinkedObject();
    Object *const linked = ActiveObject();
    if (!linked || !findFacing(linked)) {
        SwapLinkedObject();
        return;
    }
    if (facing != currentFacing) linked->SetFacingAndNotify(&facing);
    ClearPlacementIcons();
    CreatePlacementIcons();
    mModel.Find(linked);
}

// 0x67a49d
void cTSUserToolObject::FaceRoad()
{
    Object *const object = ActiveObject();
    if (!object) return;

    nTSWorld::cIWorldDB *const world = worldsvc::GetWorldDB();
    const int32_t maxX = world->GetMaxX();
    const int32_t maxY = world->GetMaxY();
    const auto isRoad = [](int32_t x, int32_t y) {
        const int32_t tile[3] = {x, y, 0};
        return worldheights::TerrainTypeIsRoad(tile);
    };
    int32_t facing = 4;
    if (isRoad(0, 0) && isRoad(0, maxY)) {
        facing = 6;
    } else if (isRoad(maxX, 0) && isRoad(maxX, maxY)) {
        facing = 2;
    } else if (isRoad(0, 0) && isRoad(maxX, 0)) {
        facing = 0;
    }
    if (facing != object->GetFacingNotch()) ActiveUndoable()->TurnObject(&facing);
}

// 0x67ebdf
void cTSUserToolObject::KeepInsideLotEdge(GroundCursorPos *position)
{
    PartRef part = objectparts::LeadPart(ActiveObject());
    const int32_t facing = ActiveObject()->GetFacingNotch();
    for (; part; part = part->GetNextHost()) {
        if (!part->GetMainObject()->IsAttribute28Bit8Set()) continue;
        float offset[3];
        ObjectPlacement::PartOffsetFromLead(offset, part.Get(), &facing);
        switch (facing) {
        case 0: position->y = offset[1] + kLowEdgeMargin; return;
        case 2:
            position->x = static_cast<float>(worldsvc::GetWorldDB()->GetMaxX()) + offset[0] - kHighEdgeMargin;
            return;
        case 4:
            position->y = static_cast<float>(worldsvc::GetWorldDB()->GetMaxY()) + offset[1] - kHighEdgeMargin;
            return;
        case 6: position->x = offset[0] + kLowEdgeMargin; return;
        }
    }
}

// 0x67e965
int32_t cTSUserToolObject::PickRoofPosition(int32_t x, int32_t y, WorldPoint *out)
{
    if (!mSceneGraphWin) return -1;
    float point[3];
    float distance;
    const int32_t roof = mSceneGraphWin->PickRoof(x, y, point, &distance);
    if (roof != -1) {
        WorldPoint position;
        *out = *worldheights::WithLevelOfGround(&position, point);
    }
    return roof;
}

// 0x67dfee
bool cTSUserToolObject::PickScenePosition(int32_t x, int32_t y, WorldPoint *out)
{
    nGZCompGeom::Ray3 mouse;
    nGZCompGeom::cRay3 ray(*mSceneGraphWin->ScreenToWorldRay(&mouse, x, y));
    auto *const strategies = static_cast<nTSSG::cIQueryStrategyManager *>(SceneSystem()->GetQueryStrategyManager());
    const cRZAutoRefCount<nGZSceneGraph::cINearerIntersectionQueryStrategy> strategy(strategies->GetNearer2000000());
    auto *const scene = static_cast<nGZSceneGraph::cISceneNode *>(mSceneGraphWin->GetRootSceneNode());

    float distance = FLT_MAX;
    if (!scene->SceneRayCast(&distance, strategy.Get(), &ray)) return false;

    const nGZCompGeom::Vec3 hit = ray.PointAt(distance);
    int32_t hitBits[3];
    std::memcpy(hitBits, &hit.x, sizeof(hitBits));
    int32_t nearestBits[3];
    worldmath::WithTileValue(nearestBits, hitBits);
    std::memcpy(out, nearestBits, sizeof(*out));

    // Anything that is not raised on a deck foundation belongs to the level below.
    nTSWorld::WorldTile tile;
    worldmath::PositionToTileQuadrant(reinterpret_cast<worldmath::TileQuadrant *>(&tile), &out->x);
    const uint32_t foundation = worldsvc::GetWorldDB()->GetDeckFoundation(&tile);
    if (!worldcatalog::IsDeckFoundation(&foundation)) --out->level;
    return true;
}

// 0x67e7d4
bool cTSUserToolObject::PickUpStairsAt(GroundCursorPos position)
{
    nTSWorld::WorldTile tile;
    worldmath::PositionToTile(&tile.x, &position.x);
    nTSWorld::cIWorldDB *const world = worldsvc::GetWorldDB();
    if (!world) return false;
    const int32_t objects = world->CountObjects(&tile);
    for (int32_t index = 0; index < objects; ++index) {
        auto *const object = static_cast<Object *>(worldobjects::TileObject(index, &tile, 1));
        if (!object || static_cast<int16_t>(object->GetAttribute(kPlacementTypeAttribute)) != kModularStairsType) continue;
        return placementrules::PickUpGroup(object->GetGroupIndex(), mStairsUndoable.Get(), &mSnapState);
    }
    return false;
}

// ---- ending it ----

// 0x67b275
void cTSUserToolObject::DeleteActiveObject()
{
    if (!HasActivePlacement()) return;
    Object *const object = ActiveObject();
    if (!object) return;

    if (IsRewardMode()) {
        if (mPlacingNew) {
            CancelPlacement();
            return;
        }
        GroundCursorPos position;
        SnapPosition(&position, &mPosition);
        ObjectPlacement::SnapState errors;
        errors.Add(ObjectPlacement::SnapErrorReport(kCannotDeleteHere, ObjectPlacement::kOnGround,
                                                    reinterpret_cast<const ObjectPlacement::Vec3 &>(position)));
        UserToolBuyBuildHelpers::ShowSnapErrors(this, &errors, 1);
        return;
    }

    if (MayDelete(this, object) && DeleteHeldObject()) objecttool::PostPlacementEnded();
}

// 0x6812d4
bool cTSUserToolObject::DeleteObjectOf(nTSSG::cIObject *model)
{
    Object *const object = model->GetOwner();
    if (!MayDelete(this, object)) return false;

    cRZAutoRefCount<cTSUserToolUndoableObject> record;
    undorecords::Renew(record, mUndoManager);
    if (record->PickUpObject(object) && record->DeleteObject()) {
        PushObjectUndoable(record.Get());
        return true;
    }
    record->Commit();
    record->Shutdown();
    return false;
}

// 0x67a9c6
void cTSUserToolObject::EndPlacement(bool revert)
{
    SetPlacementValid(true);
    if (mUndoable && mLinkedUndoable) {
        // The one of the pair that stays gets its own look back.
        const auto &kept = objecttool::HasNoLinkedObject(ActiveObject()) ? mUndoable : mLinkedUndoable;
        if (Object *const object = kept->mObject.Get()) {
            ObjectModelRef model;
            if (model.Find(object)) objecttool::SetModelValid(model.Get(), true);
        }
    }
    ClearPlacementIcons();
    mModel.Reset();
    SetCursor(mDefaultCursor);
    UserToolBuyBuildHelpers::EnableToolShortcuts(this, false);

    RenewUndoable(mWallUndoable, mUndoManager, revert);
    RenewUndoable(mStairsUndoable, mUndoManager, revert);
    if (mUndoable) {
        if (revert) {
            mUndoable->Commit();
            Object *const object = mUndoable->mObject.Get();
            if (object && object->NotifiesWorldOnUnplace()) mUndoable->PostWorldChangedMessage(kObjectChanged);
        }
        RenewUndoable(mUndoable, mUndoManager, false);
    }
    RenewUndoable(mLinkedUndoable, mUndoManager, revert);
    RenewUndoable(mFloorUndoable, mUndoManager, revert);
    RenewUndoable(mHeightUndoable, mUndoManager, revert);
    RenewUndoable(mFoundationUndoable, mUndoManager, revert);
}

// 0x67a984
void cTSUserToolObject::RevertSurroundings()
{
    if (mFloorUndoable) mFloorUndoable->Commit();
    if (mHeightUndoable) mHeightUndoable->Commit();
    if (mWallUndoable) mWallUndoable->Commit();
}

// 0x67f07f
void cTSUserToolObject::PostObjectPickedUp(Object *object)
{
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    if (!message) return;
    message->SetType(kObjectPickedUpMessage);
    message->SetData1(static_cast<int16_t>(object->GetObjectId()));

    ObjectPlacement::SnapState errors;
    if (!objecttool::CanSell(object)) {
        errors.Add(ObjectPlacement::SnapErrorReport(placementrules::kCannotMove, object, 0));
    }
    placementrules::CanMoveObject(object, &errors);

    cRZString reasons;
    for (auto [code, report] : errors.ReportsByCode()) {
        // The message lookup is written over its own view of a report (simantics/SnapReport.h).
        cRZAutoRefCount<cIGZString> reason;
        if (!reinterpret_cast<::SnapErrorReport &>(report).LookupMessage(reason.AsPPVoid())) continue;
        if (!reason || reason->Strlen() == 0) continue;
        reasons += reason->ToChar();
        reasons += "\n";
    }
    if (reasons.Strlen() != 0) {
        const cRZAutoRefCount<cRZString> text(new cRZString(reasons.ToChar()));
        message->SetString(text.Get());
    }
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(message.Get(), false);
}

// ---- its looks ----

// 0x682919
void cTSUserToolObject::ShowModelInsideWorld(nTSWorld::cIWorldDB *world, const WorldPoint *position, Object *object)
{
    if (!mModel) mModel.Find(object);
    if (!mModel || !world->IsInWorldPoint(position)) return;

    if (!mModel->TestOption(kShownOption)) ShowShapes(mModel.Get(), true);
    mModel->SetOption(kShownOption, true);
}

void cTSUserToolObject::ShowShapes(nTSSG::cIObject *model, bool shown)
{
    const nRZSceneGraph::cBranchNodesMaskBitAndIIDFilter shapes(kShapeFilterBit, kShapeRefIid);
    NodeRange range;
    for (model->MakeIterator44(&range, 0, &shapes); !range.mCursor->IsEqual(range.mEnd); range.mCursor->Next()) {
        range.mCursor->Get()->SetFlag(kVisibleFlag, shown);
    }
    model->SetAllOptionsShown(shown);
}

// 0x67adfa
cIRenderableNode *cTSUserToolObject::CreateIconNode(const char *modelName)
{
    cRZAutoRefCount<cICompositionTreeNode> model;
    SceneSystem()->FindModel(modelName, nullptr, nullptr, cICompositionTreeNode::kIid, model.AsPPVoid(), nullptr);
    const cRZAutoRefCount<cIRenderableNode> shape(
        static_cast<cIRenderableNode *>(nGZSceneGraph::ShapeRefOfNodeOrSubtree(model.Get())));
    if (!shape) return nullptr;

    shape->GetParent()->RemoveChild(shape.Get());
    shape->RemoveLayerBits(kAllLayers);
    shape->AddLayer("WhiteAmbient");
    SceneManager()->AddNode(shape.Get());
    return shape.Get(); // the scene holds it
}

// 0x67ad53
void cTSUserToolObject::AddPlacementIcons()
{
    PlacementIcons icons;
    icons.mNodes[PlacementIcons::kGood] = CreateIconNode(ts2_rva_1023ba0);
    icons.mNodes[PlacementIcons::kBad] = CreateIconNode(ts2_rva_1023ba4);
    mPlacementIcons.push_back(icons);
}

// 0x67fa7f
cIRenderableNode *cTSUserToolObject::IconNode(uint32_t index, uint32_t which) const
{
    if (index >= mPlacementIcons.size() || which >= PlacementIcons::kIconCount) return nullptr;
    return mPlacementIcons[index].mNodes[which].Get();
}

// 0x67ea47
void cTSUserToolObject::ShowPlacementIcons(uint32_t which)
{
    const auto pairs = static_cast<int32_t>(mPlacementIcons.size());
    for (int32_t index = 0; index < pairs; ++index) {
        for (uint32_t icon = 0; icon < PlacementIcons::kIconCount; ++icon) {
            const cRZAutoRefCount<cIRenderableNode> node(IconNode(index, icon));
            node->SetFlag(kVisibleFlag, icon == which);
        }
    }
}

// 0x67d792
void cTSUserToolObject::MovePlacementIcons(uint32_t index, const float *position, const float *rotation)
{
    const WorldPoint point{position[0], position[1], 0};
    const bool inWorld = mWorldDB->IsInWorldPoint(&point);
    for (uint32_t icon = 0; icon < PlacementIcons::kIconCount; ++icon) {
        const cRZAutoRefCount<cIRenderableNode> node(IconNode(index, icon));
        if (!node) continue;
        node->SetTranslation(position);
        node->SetRotation(rotation);
        const cRZAutoRefCount<cICompositionTreeNode> parent(node->GetParent());
        if (inWorld && !parent) {
            if (nTSSG::cISceneManager *const scene = SceneManager()) scene->AddNode(node.Get());
        } else if (!inWorld && parent) {
            parent->RemoveChild(node.Get());
        }
    }
}

// 0x67e870
void cTSUserToolObject::ClearPlacementIcons()
{
    const auto pairs = static_cast<int32_t>(mPlacementIcons.size());
    for (int32_t index = 0; index < pairs; ++index) {
        for (uint32_t icon = 0; icon < PlacementIcons::kIconCount; ++icon) {
            const cRZAutoRefCount<cIRenderableNode> node(IconNode(index, icon));
            const cRZAutoRefCount<cICompositionTreeNode> parent(node->GetParent());
            if (parent) parent->RemoveChild(node.Get());
        }
    }
    mPlacementIcons.clear();
}

// 0x67ad20
void cTSUserToolObject::ForgetPlacementIcons() { mPlacementIcons.clear(); }
