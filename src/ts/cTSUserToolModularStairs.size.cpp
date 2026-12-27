// The tool that puts up flights of modular stairs (src/ts/cTSUserToolModularStairs.h). Built for size, as the original is.
#include "ts/cTSUserToolModularStairs.h"

#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/cTSObject.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/cRZMessage2Standard.h"
#include "sg/SGUtilities.h"
#include "sg/SgSystemService.h"
#include "sg/cITSSGSystem.h"
#include "sg/cObject.h"
#include "sg/cSceneManager.h"
#include "simantics/SimGeometry.h"
#include "ts/ObjectModelRef.h"
#include "ts/ObjectPlacementPermissions.h"
#include "ts/UndoRecords.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSProductBuildStructures.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSUserToolAwningParts.h"
#include "ts/cTSUserToolModularStairsFlight.h"
#include "ui/cTSWinSceneGraph.h"
#include "world/WallPlacementShapes.h" // Round
#include "world/WorldHeights.h"
#include "world/WorldLotQueries.h"

#include <algorithm>
#include <cmath>

using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIRenderableNode;
using nTSWorld::WorldCell;
using nTSWorld::WorldPoint;
using nTSWorld::WorldTile;
using ObjectPlacement::SnapState;
using worldmath::TileQuadrant;

namespace {

constexpr uint32_t kCursorRestedMessage = 0xed8b95b3;
constexpr uint32_t kRestMilliseconds = 250;
constexpr uint32_t kDeleteKeyMessage = 0xecb3fb43;
constexpr uint32_t kChangeToolMessage = 0xac4dffc4; // data 1 is the class of the tool to go to
constexpr uint32_t kObjectTool = 0x492def1c;

constexpr int32_t kStairsKind = 0xb; // of an object: a step
constexpr int32_t kLandingKind = 0xc;

constexpr uint8_t kWholeTile = 0xf;
constexpr int32_t kStepsPerTile = 4;
constexpr float kHalfTile = 0.5f;
constexpr float kDeckHeight = 0.75f;
constexpr float kPastEnd = 0.251f; // a step and a little: from where a flight ends to the tile its last step is on
constexpr float kPi = 3.1415927f;
constexpr uint32_t kAllLayers = 0xffffffff;

WorldPoint PointOf(const GroundCursorPos &position) { return {position.x, position.y, position.level}; }

WorldCell TileAt(const float *position)
{
    WorldCell tile;
    worldmath::PositionToTile(&tile.x, position);
    return tile;
}

bool IsSameTile(const WorldCell &a, const WorldCell &b) { return a.x == b.x && a.y == b.y && a.level == b.level; }

WorldCell TileOf(const TileQuadrant &quadrant) { return {quadrant.x, quadrant.y, quadrant.level}; }

nTSSG::cISceneManager *SceneManager() { return static_cast<nTSSG::cISceneManager *>(nTSSG::GetCachedSceneManager()); }

cIGZMessageServer2 *MessageServer() { return static_cast<cIGZMessageServer2 *>(GetCachedMessageServer()); }

// The tools answer the message target's slot 3 with their own.
cIGZMessageTarget2 *MessageTargetOf(cITSUserTool *tool) { return reinterpret_cast<cIGZMessageTarget2 *>(tool); }

// In eighths of a turn, as stairsplacement has it.
int32_t FacingOf(uint8_t quadrant)
{
    switch (quadrant) {
    case 1: return 2;
    case 2: return 0;
    case 4: return 6;
    case 8: return 4;
    }
    return 0;
}

template <class Record> void Replace(cRZAutoRefCount<Record> &record, cITSUserToolUndoManager *manager)
{
    record->Commit();
    record->Shutdown();
    undorecords::Renew(record, manager);
}

} // namespace

// 0x699d19
cTSUserToolModularStairs::cTSUserToolModularStairs() {}

// 0x699e0d
cTSUserToolModularStairs::~cTSUserToolModularStairs() noexcept = default;

// 0x69a37e
cIGZUnknown *__cdecl cTSUserToolModularStairs::Create() { return new cTSUserToolModularStairs; }

// 0x69a3b3
uint32_t cTSUserToolModularStairs::UnidentifiedSlot15() { return kClassId; }

// 0x69a4b2
bool cTSUserToolModularStairs::Init(uint32_t a1)
{
    cTSUserToolGroundCursor::Init(a1);
    MessageServer()->AddNotification(MessageTargetOf(this), kCursorRestedMessage);
    mRestTimer.SetPeriod(kRestMilliseconds);
    mRestTimer.SetUnidentified10(kRestMilliseconds);
    mRestTimer.SetCallback(&OnCursorRested, nullptr);
    if (!a1) return true;

    mStairsId = toolparts::ChosenId(a1);
    if (IsUndoCostSuppressed()) {
        mStepPrice = 0;
    } else {
        const cRZAutoRefCount<cITSProductModularStairs> product(
            static_cast<cITSProductModularStairs *>(TSGlobals()->GetCatalog()->FindStairs(mStairsId)));
        mStepPrice = product->GetPrice();
    }
    undorecords::Renew(mPreviewHeights, mUndoManager);
    undorecords::Renew(mHeights, mUndoManager);
    undorecords::Renew(mStairs, mUndoManager);

    mIcons[kTopGood] = FindIcon(ts2_rva_1028d68);
    mIcons[kTopBad] = FindIcon(ts2_rva_1028d6c);
    mIcons[kEndGood] = FindIcon(ts2_rva_1028d70);
    mIcons[kEndBad] = FindIcon(ts2_rva_1028d74);
    mIcons[kArrow] = FindIcon(ts2_rva_1028d78);
    ReplaceCursorEffect(ts2_rva_1028d7c);
    HideCursorEffect(); // the icons are the cursor while placing
    return true;
}

// 0x69b0b2
bool cTSUserToolModularStairs::Shutdown()
{
    MessageServer()->RemoveNotification(MessageTargetOf(this), kCursorRestedMessage);
    mRestTimer.Stop();
    if (mPreviewHeights) {
        mPreviewHeights->Shutdown();
        mPreviewHeights = nullptr;
    }
    if (mHeights) {
        mHeights->Shutdown();
        mHeights = nullptr;
    }
    if (mStairs) {
        mStairs->Shutdown();
        mStairs = nullptr;
    }
    // ORIGINAL-BUG: 0x69b0b2 does not go on to cTSUserToolGroundCursor::Shutdown: the cursor's effect is not stopped here, only
    // let go of by the destructor.
    return true;
}

// 0x69b529
void __cdecl cTSUserToolModularStairs::OnCursorRested(void *)
{
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(kCursorRestedMessage);
    MessageServer()->MessagePost(message.Get(), false);
}

// 0x69a29e
bool cTSUserToolModularStairs::UnidentifiedSlot3(uint32_t message)
{
    if (cTSUserToolGroundCursor::UnidentifiedSlot3(message)) return true;
    if (!message) return false;

    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (!reinterpret_cast<cIGZMessage2 *>(message)->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid()) ||
        standard->GetType() != kCursorRestedMessage) {
        return false;
    }
    mRestTimer.Stop();
    HideIcons();
    RenewRecords();
    mReport.Reset();
    if (mMode == kPlace && mCursorOnLot) {
        const GroundCursorPos position = mCursorPos;
        SetTop(&position);
        PreviewToGround();
    }
    return true;
}

// 0x69a773
uint32_t cTSUserToolModularStairs::UnidentifiedSlot10(uint32_t message, uint32_t a2)
{
    if (static_cast<uint8_t>(a2) != 0) return true;
    if (!message) return false;
    if (reinterpret_cast<cIGZMessage2 *>(message)->GetType() != kDeleteKeyMessage) {
        return cTSUserToolGroundCursor::UnidentifiedSlot10(message, 0);
    }
    OnDeactivateTool();
    const cRZAutoRefCount<cRZMessage2Standard> change(new cRZMessage2Standard);
    change->SetType(kChangeToolMessage);
    change->SetData1(kObjectTool);
    change->SetData2(0);
    MessageServer()->MessagePost(change.Get(), false);
    return true;
}

// 0x69b11a
void cTSUserToolModularStairs::UnidentifiedSlot11(uint32_t command)
{
    if (mRestTimer.IsActive()) mRestTimer.Stop();
    RenewRecords();
    switch (static_cast<uint16_t>(command)) {
    case kCommandPlace:
    case kCommandUnidentifiedPlace:
        mMode = kPlace;
        HideCursorEffect();
        break;
    case kCommandDemolish:
    case kCommandUnidentifiedDemolish:
        mMode = kDemolish;
        ShowCursorEffect();
        HideIcons();
        break;
    }
}

// 0x69af8e
void cTSUserToolModularStairs::UnidentifiedSlot13()
{
    if (!mRevealing) return;
    if (mNextStep >= static_cast<int32_t>(mStairs->GetObjectCount())) {
        mRevealing = false;
        return;
    }
    ObjectModelRef model;
    model.Find(mStairs->GetObjectAt(mNextStep));
    nGZSceneGraph::SetBoundFlagInTree(model.Get(), 1, 0, 0, 0xffffffff, 0xffffffff);
    ++mNextStep;
}

// 0x69a84e
void cTSUserToolModularStairs::OnEventDown(const int32_t *pos)
{
    cTSUserToolGroundCursor::OnEventDown(pos);
    if (mMode != kDemolish) return;
    mPickedGroup = GroupAt(pos[0], pos[1]);
    ReplaceCursorEffect(ts2_rva_1028d80);
}

// 0x69a889
void cTSUserToolModularStairs::OnEventUp(const int32_t *pos)
{
    cTSUserToolGroundCursor::OnEventUp(pos);
    if (mMode != kDemolish) return;
    if (mPickedGroup != kNoGroup && GroupAt(pos[0], pos[1]) == mPickedGroup) {
        SnapState report; // nobody is told why it may not go
        if (placementrules::PickUpGroup(mPickedGroup, mStairs.Get(), &report)) {
            KeepFlight();
            toolparts::PlayToolSound(ts2_rva_10de61c);
        }
    }
    ReplaceCursorEffect(ts2_rva_1028d7c);
}

// 0x69aada
void cTSUserToolModularStairs::OnEventMove(const int32_t *pos)
{
    cTSUserToolGroundCursor::OnEventMove(pos);
    if (mMode != kDemolish) return;

    fx::Vector3 place;
    if (!PickObjectNear(pos[0], pos[1], &place.x, nullptr)) {
        GroundCursorPos floor{-1.0f, -1.0f, 0};
        if (!PickFloorOrTerrain(pos[0], pos[1], &floor.x, false)) return;
        worldmath::WithGroundHeight(&place.x, &floor.x);
    }
    SetCursorEffectPosition(&place);
}

// 0x69a269
void cTSUserToolModularStairs::OnDeactivateTool()
{
    cTSUserToolGroundCursor::OnDeactivateTool();
    HideIcons();
    CommitRecords();
}

// 0x699f0f
void cTSUserToolModularStairs::UnidentifiedSlot50()
{
    HideIcons();
    CommitRecords();
}

void cTSUserToolModularStairs::CommitRecords()
{
    if (mPreviewHeights) mPreviewHeights->Commit();
    if (mHeights) mHeights->Commit();
    if (mStairs) mStairs->Commit();
}

// 0x69aab0
void cTSUserToolModularStairs::UnidentifiedSlot55(GroundCursorPos *)
{
    if (mMode == kPlace && !mRestTimer.IsActive()) mRestTimer.StartOnce(0, nullptr);
}

// 0x69a942
void cTSUserToolModularStairs::UnidentifiedSlot56(GroundCursorPos *pos)
{
    if (mMode != kPlace) return;
    HideIcons();
    RenewRecords();
    SetTop(pos);
    WorldPoint end = PointOf(*pos);
    stairsplacement::PlaceFlightToGround(mStairsId, &mTop, !IsUndoCostSuppressed(), &end, mHeights.Get(), mStairs.Get(),
                                         &mReport);
}

// 0x69ab77
void cTSUserToolModularStairs::UnidentifiedSlot57(void *pos)
{
    if (mMode != kPlace || mUnidentified4C) return;
    const auto *const cursor = static_cast<const GroundCursorPos *>(pos);
    const bool affordable = UserToolBuyBuildHelpers::CanAfford(mCost);
    if (mReport.Reports().empty() && affordable) {
        HideIcons();
        RenewRecords();
        mReport.Reset();
        if (IsSameTile(TileAt(&cursor->x), TileOf(mTop))) {
            SetTop(cursor);
            WorldPoint end{-1.0f, -1.0f, 0};
            stairsplacement::PlaceFlightToGround(mStairsId, &mTop, !IsUndoCostSuppressed(), &end, mHeights.Get(),
                                                 mStairs.Get(), &mReport);
        } else {
            const WorldPoint end = PointOf(*cursor);
            stairsplacement::PlaceFlight(mStairsId, &mTop, true, !IsUndoCostSuppressed(), &end, mHeights.Get(),
                                         mStairs.Get(), &mReport);
        }
        if (mReport.Reports().empty()) {
            KeepFlight();
            toolparts::PlayToolSound(ts2_rva_10de61c);
        } else {
            UserToolBuyBuildHelpers::ShowSnapErrors(this, &mReport, 1);
            RenewRecords();
        }
    } else {
        if (!affordable) ShowErrorTooltip(false);
        UserToolBuyBuildHelpers::ShowSnapErrors(this, &mReport, 1);
        HideIcons();
        RenewRecords();
    }
    Replace(mPreviewHeights, mUndoManager);
}

// 0x69a9c2
void cTSUserToolModularStairs::UnidentifiedSlot58(GroundCursorPos *pos)
{
    if (mMode != kPlace || mUnidentified4C) return;
    if (IsSameTile(TileAt(&pos->x), TileOf(mTop))) {
        TileQuadrant quadrant;
        worldmath::PositionToTileQuadrant(&quadrant, &pos->x);
        if (IsSameTile(TileOf(quadrant), TileOf(mTop)) && quadrant.quadrant == mTop.quadrant) return;
        HideIcons();
        RenewRecords();
        mReport.Reset();
        SetTop(pos);
        PreviewToGround();
    } else {
        mRevealing = false;
        HideIcons();
        RenewRecords();
        mReport.Reset();
        PreviewTo(pos, true, &mReport);
    }
}

// 0x699fd1
void cTSUserToolModularStairs::SetTop(const GroundCursorPos *position)
{
    TileQuadrant top;
    worldmath::PositionToTileQuadrant(&top, &position->x);
    const uint8_t side = top.quadrant;
    mTop.x = top.x;
    mTop.y = top.y;
    mTop.level = top.level;
    mTop.quadrant = side;

    const auto hasFloor = [this](const WorldCell &tile, uint8_t quadrant) {
        const WorldTile at{tile.x, tile.y, tile.level};
        return mWorldDB->HasFloorOrGround(&at, quadrant, true);
    };
    const auto neighbour = [&top](uint8_t direction) {
        WorldCell tile;
        worldmath::NeighbourTile(&tile.x, &top.x, direction);
        return tile;
    };
    if (!hasFloor(TileOf(top), kWholeTile)) return;

    // Where the floor ends, or a deck does, is a good way down.
    const uint8_t opposite = worldmath::OppositeQuadrant(side);
    const WorldCell next = neighbour(side);
    const TileQuadrant nextQuadrant{next.x, next.y, next.level, opposite};
    const bool deckHere = worldheights::IsDeckFoundationKind4Tile(&top);
    const bool deckNext = worldheights::IsDeckFoundationKind4Tile(&nextQuadrant);
    if (!hasFloor(next, opposite) || deckHere != deckNext) return;

    // Else to the left or right, in the half of the tile the position is in, or back.
    const float x = position->x - static_cast<float>(top.x);
    const float y = position->y - static_cast<float>(top.y);
    uint8_t first = 0, second = 0;
    bool nearFirst = false;
    switch (side) {
    case 1:
        first = 2;
        second = 8;
        nearFirst = y > kHalfTile;
        break;
    case 2:
        first = 4;
        second = 1;
        nearFirst = x > kHalfTile;
        break;
    case 4:
        first = 8;
        second = 2;
        nearFirst = kHalfTile > y;
        break;
    case 8:
        first = 1;
        second = 4;
        nearFirst = kHalfTile > x;
        break;
    }
    const bool floorAtFirst = hasFloor(neighbour(first), first);
    const bool floorAtSecond = hasFloor(neighbour(second), second);
    if (floorAtFirst && floorAtSecond) {
        if (!hasFloor(neighbour(opposite), opposite)) mTop.quadrant = opposite;
    } else if (floorAtFirst) {
        mTop.quadrant = second;
    } else if (floorAtSecond) {
        mTop.quadrant = first;
    } else {
        mTop.quadrant = nearFirst ? first : second;
    }
}

// 0x69b293
void cTSUserToolModularStairs::PreviewToGround()
{
    WorldPoint end{-1.0f, -1.0f, 0};
    if (!stairsplacement::PlaceFlightToGround(mStairsId, &mTop, !IsUndoCostSuppressed(), &end, mPreviewHeights.Get(),
                                              nullptr, &mReport)) {
        ShowNoFlight();
        return;
    }
    ShowEnd(end);
    if (!IsSameTile(mEnd, mLastEnd)) {
        toolparts::PlayToolSound(ts2_rva_10de618);
        mLastEnd = mEnd;
    }
    PriceFlight(&end, true);
    toolindicators::ShowCost(this, mCost);
}

// 0x69b401
void cTSUserToolModularStairs::PreviewTo(const GroundCursorPos *position, bool wholeTiles, SnapState *)
{
    const WorldPoint end = PointOf(*position);
    if (!stairsplacement::PlaceFlight(mStairsId, &mTop, wholeTiles, !IsUndoCostSuppressed(), &end, mPreviewHeights.Get(),
                                      nullptr, &mReport)) {
        ShowNoFlight();
        return;
    }
    ShowEnd(end);
    PriceFlight(&end, wholeTiles);
    toolindicators::ShowCost(this, mCost);
}

void cTSUserToolModularStairs::ShowEnd(const WorldPoint &end)
{
    WorldPoint past = end;
    switch (mTop.quadrant) {
    case 1: past.x -= kPastEnd; break;
    case 2: past.y += kPastEnd; break;
    case 4: past.x += kPastEnd; break;
    case 8: past.y -= kPastEnd; break;
    }
    mEnd = TileAt(&past.x);
    ShowGoodIcons();
}

void cTSUserToolModularStairs::ShowNoFlight()
{
    mEnd = TileOf(mTop);
    ShowBadIcon();
    toolindicators::HideCost(this);
}

// 0x699f3d
void cTSUserToolModularStairs::PriceFlight(const WorldPoint *end, bool wholeTiles)
{
    WorldPoint top;
    simgeom::TileCentre(&top.x, &mTop.x);
    const float length = std::max(std::fabs(end->y - top.y), std::fabs(end->x - top.x));
    int32_t steps = wallplacement::Round((length - kHalfTile) * kStepsPerTile);
    if (wholeTiles) steps = (steps + kStepsPerTile - 1) / kStepsPerTile * kStepsPerTile;
    mCost = mStepPrice * steps;
}

// 0x69b183
void cTSUserToolModularStairs::KeepFlight()
{
    if (static_cast<int32_t>(mStairs->GetObjectCount()) <= 0) return;
    UserToolBuyBuildHelpers::AddPreChild(mStairs.Get(), mHeights.Get());
    PushUndoable(mStairs.Get());
    mPreviewHeights->Shutdown();
    undorecords::Renew(mPreviewHeights, mUndoManager);
    undorecords::Renew(mHeights, mUndoManager);
    undorecords::Renew(mStairs, mUndoManager);
}

// 0x69ad57
void cTSUserToolModularStairs::RenewRecords()
{
    Replace(mPreviewHeights, mUndoManager);
    Replace(mStairs, mUndoManager);
    Replace(mHeights, mUndoManager);
}

// 0x69b23c
uint32_t cTSUserToolModularStairs::GroupAt(int32_t x, int32_t y)
{
    float point[3];
    nTSSG::cIObject *const model = PickObjectNear(x, y, point, nullptr);
    if (!model) return kNoGroup;
    ifaces::cTSObject *const object = model->GetOwner();
    if (!object) return kNoGroup;
    const int32_t kind = object->ObjectKind();
    return kind == kStairsKind || kind == kLandingKind ? object->GetGroupIndex() : kNoGroup;
}

// 0x69b028
void cTSUserToolModularStairs::ShowGoodIcons()
{
    ShowIcon(kTopGood, mTop);
    if (!IsSameTile(TileOf(mTop), mEnd)) ShowIcon(kEndGood, {mEnd.x, mEnd.y, mEnd.level, kWholeTile});
    ShowIcon(kArrow, mTop);
}

// 0x69af73
void cTSUserToolModularStairs::ShowBadIcon() { ShowIcon(kTopBad, mTop); }

// 0x69a3b9
void cTSUserToolModularStairs::HideIcons()
{
    const WorldTile top{mTop.x, mTop.y, mTop.level};
    if (mWorldDB->IsInside(&top)) {
        HideIcon(kArrow, top.level);
        HideIcon(kTopGood, top.level);
        HideIcon(kTopBad, top.level);
    }
    const WorldTile end{mEnd.x, mEnd.y, mEnd.level};
    if (mWorldDB->IsInside(&end)) {
        HideIcon(kEndGood, end.level);
        HideIcon(kEndBad, end.level);
    }
    toolindicators::HideCost(this);
}

void cTSUserToolModularStairs::ShowIcon(Icon icon, const TileQuadrant &place)
{
    PlaceIcon(&place, mIcons[icon].Get());
    mIconShown[icon] = true;
}

void cTSUserToolModularStairs::HideIcon(Icon icon, int32_t level)
{
    if (!mIconShown[icon]) return;
    SceneManager()->RemoveNodeFromFrame(mIcons[icon].Get(), level);
    mIconShown[icon] = false;
}

// 0x69adff
void cTSUserToolModularStairs::PlaceIcon(const TileQuadrant *place, cIRenderableNode *node)
{
    const float axisX = ts2_rva_1028898, axisY = ts2_rva_102889c, axisZ = ts2_rva_10288a0;
    const float scale = 1.0f / static_cast<float>(std::sqrt(static_cast<double>(axisX * axisX + axisY * axisY + axisZ * axisZ)));
    const float halfAngle = static_cast<float>(FacingOf(place->quadrant)) * kPi * 0.25f * 0.5f;
    const auto sine = static_cast<float>(std::sin(static_cast<double>(halfAngle)));
    const auto cosine = static_cast<float>(std::cos(static_cast<double>(halfAngle)));
    const float rotation[4] = {axisX * scale * sine, axisY * scale * sine, axisZ * scale * sine, cosine};
    node->SetRotation(rotation);

    float position[3];
    worldmath::TileCentreOnGround(position, &place->x);
    if (worldlot::AnyQuadrantIsDeckFoundationKind4(place)) position[2] += kDeckHeight;
    node->SetTranslation(position);
    SceneManager()->AddNodeToFrame(node, place->level);
}

// 0x78e5a2
cRZAutoRefCount<cIRenderableNode> cTSUserToolModularStairs::FindIcon(const char *modelName)
{
    cRZAutoRefCount<cICompositionTreeNode> model;
    static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService())
        ->FindModel(modelName, nullptr, nullptr, cICompositionTreeNode::kIid, model.AsPPVoid(), nullptr);
    const cRZAutoRefCount<cIRenderableNode> shape(
        static_cast<cIRenderableNode *>(nGZSceneGraph::ShapeRefOfNodeOrSubtree(model.Get())));
    if (shape) {
        shape->RemoveLayerBits(kAllLayers);
        shape->AddLayer("WhiteAmbient");
    }
    return shape;
}
