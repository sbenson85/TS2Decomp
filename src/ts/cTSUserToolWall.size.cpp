// The tool that builds walls and fences (src/ts/cTSUserToolWall.h). Built for size, as the original is.
#include "ts/cTSUserToolWall.h"

#include "compgeom/CompGeom.h"
#include "gz/cHitTrackPlayerServices.h" // GetCachedSoundSystem
#include "gz/cIGZMessage2Standard.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/cIGZVariant.h"
#include "ts/UndoRecords.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSProductPartition.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSUserToolWallFloorIndicators.h"
#include "world/WallPlacementRules.h"
#include "world/WorldCatalog.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/cPartitionManager.h"
#include "world/cWallGraph.h"

#include <algorithm>

using nTSWorld::LayerVertex;
using wallplacement::RemovedKind;
using wallplacement::WallShape;

namespace {

constexpr uint32_t kMessageToggleOctagon = 0x314798ac;
constexpr uint32_t kMessageToggleDiagonalRoom = 0x714798ee;
constexpr uint32_t kMessageSmallerOctagon = 0x51462721;
constexpr uint32_t kMessageLargerOctagon = 0x9146274c;
constexpr uint32_t kMessageTurn = 0xacb3a629; // data 1 above 0: one way, else the other

// What a wall part of the catalogue draws (cITSProductPartition::GetVariant).
constexpr uint32_t kVariantWall = 0;
constexpr uint32_t kVariantRoom = 1;
constexpr uint32_t kVariantDiagonalRoom = 2;
constexpr uint32_t kVariantOctagon = 3;

constexpr int32_t kSmallestOctagon = 3;
constexpr int32_t kFacings = 8;

constexpr uint32_t kPlaySoundEvent = 1;
constexpr uint32_t kCursorArrow = 1;
constexpr uint32_t kCursorBusy = 0xf;
constexpr uint32_t kWithWallTool = 1; // RemoveWalls' tools

constexpr const char *kRoomEffect = "roomDrawCreate";
constexpr const char *kRoomActiveEffect = "roomDrawCreateActive";
constexpr const char *kPoofEffect = "build_mode_tool_poof";

void PlaySoundKey(uint32_t key)
{
    if (cIGZSndSys *const sound = GetCachedSoundSystem()) sound->PostEvent(kPlaySoundEvent, key, 0, 0, 0);
}

GroundCursorPos PositionOf(const LayerVertex &vertex) { return {vertex.x, vertex.y, vertex.level}; }
LayerVertex VertexOf(const GroundCursorPos &position) { return {position.x, position.y, position.level}; }

// The corner of the grid nearest to the position.
LayerVertex CornerAt(const LayerVertex &position)
{
    LayerVertex corner;
    worldmath::RoundPositionDown(&corner.x, &position.x);
    return corner;
}

bool IsSamePlace(const LayerVertex &a, const LayerVertex &b)
{
    return a.level == b.level && nGZCompGeom::NearlyEqual(a.x, b.x) && nGZCompGeom::NearlyEqual(a.y, b.y);
}

fx::Vector3 OnGround(const LayerVertex &vertex)
{
    fx::Vector3 place;
    worldmath::WithGroundHeight(&place.x, &vertex.x);
    return place;
}

RemovedKind RemovedKindOf(const uint32_t *wallId)
{
    if (worldcatalog::IsKind2(wallId)) return RemovedKind::FenceArches;
    return worldcatalog::IsFenceId(wallId) ? RemovedKind::Fences : RemovedKind::Walls;
}

// A wall of the kind being taken down ends at the vertex.
bool IsWallToRemoveAt(const uint32_t *wallId, const LayerVertex &vertex)
{
    nTSWorld::cIPartitionManager *const partitions = worldsvc::GetWorldDB()->GetPartitions();
    if (!partitions) return false;
    if (partitions->HasWallVertex(&vertex))
        return !worldcatalog::IsKind1Or3(wallId) || cTSUserToolWall::HasFenceAt(&vertex);
    return worldcatalog::IsKind2(wallId) && partitions->HasUnnamedVertex(&vertex);
}

} // namespace

// 0x691995
cTSUserToolWall::cTSUserToolWall()
    : mWallId(0),
      mMode(kRun),
      mBuildMode(kRun),
      mLastMode(kRun),
      mCanBuild(false),
      mTooExpensive(false),
      mOctagonSize(kSmallestOctagon),
      mOctagonFacing(0)
{
}

// 0x691a53
cTSUserToolWall::~cTSUserToolWall() noexcept = default;

// 0x691f0a
cIGZUnknown *__cdecl cTSUserToolWall::Create() { return new cTSUserToolWall; }

// 0x691f45
bool cTSUserToolWall::Init(uint32_t a1)
{
    cTSUserToolGroundCursor::Init(a1);
    const uint32_t id = *reinterpret_cast<cIGZVariant *>(a1)->AsUint32Ref();
    if (cITSCatalog *const catalog = TSGlobals()->GetCatalog()) {
        uint32_t variant = kVariantWall;
        if (auto *const part = static_cast<cITSProductPartition *>(catalog->FindWallPart(id))) {
            mWallId = part->GetPartitionId();
            variant = part->GetVariant();
        }
        ChooseEffects(mWallId);
        switch (variant) {
        case kVariantWall: mBuildMode = kRun; break;
        case kVariantRoom: mBuildMode = kRoom; break;
        case kVariantDiagonalRoom: mBuildMode = kDiagonalRoom; break;
        case kVariantOctagon:
            mBuildMode = kOctagon;
            UserToolBuyBuildHelpers::EnableToolShortcuts(this, true);
            break;
        }
        if (variant <= kVariantOctagon) ReplaceCursorEffect(EffectFor(mBuildMode, false));
        mMode = mBuildMode;
    }
    if (!mWalls) undorecords::Renew(mWalls, mUndoManager);
    if (!mGround) undorecords::Renew(mGround, mUndoManager);
    if (!mAwnings) undorecords::Renew(mAwnings, mUndoManager);
    SetLockFloorLevel(true);
    return true;
}

// 0x692aae
bool cTSUserToolWall::Shutdown()
{
    if (mWalls) {
        mWalls->Shutdown();
        mWalls = nullptr;
    }
    if (mGround) {
        mGround->Shutdown();
        mGround = nullptr;
    }
    if (mAwnings) {
        mAwnings->Shutdown();
        mAwnings = nullptr;
    }
    HideCursorEffect();
    return true;
}

// 0x691f3f
uint32_t cTSUserToolWall::UnidentifiedSlot15() { return kClassId; }

// 0x69298e
void cTSUserToolWall::ChooseEffects(uint32_t wallId)
{
    if (worldcatalog::IsKind3(&wallId)) {
        mCreateEffect.FromChar("halfWallDrawCreate");
        mDemolishEffect.FromChar("halfWallDrawDemolish");
        mCreateActiveEffect.FromChar("halfWallDrawCreateActive");
        mDemolishActiveEffect.FromChar("halfWallDrawDemolishActive");
    } else if (worldcatalog::IsKind1Or3(&wallId) || worldcatalog::IsKind2(&wallId)) {
        const bool glass = worldcatalog::FenceDividesRoomKind1(&wallId);
        mCreateEffect.FromChar(glass ? "glassWallDrawCreate" : "fenceDrawCreate");
        mCreateActiveEffect.FromChar(glass ? "glassWallDrawCreateActive" : "fenceDrawCreateActive");
        mDemolishEffect.FromChar("fenceDrawDemolish");
        mDemolishActiveEffect.FromChar("fenceDrawDemolishActive");
    } else {
        mCreateEffect.FromChar("wallDrawCreate");
        mDemolishEffect.FromChar("wallDrawDemolish");
        mCreateActiveEffect.FromChar("wallDrawCreateActive");
        mDemolishActiveEffect.FromChar("wallDrawDemolishActive");
    }
}

const char *cTSUserToolWall::EffectFor(Mode mode, bool active)
{
    switch (mode) {
    case kRun: return (active ? mCreateActiveEffect : mCreateEffect).ToChar();
    case kDemolish: return (active ? mDemolishActiveEffect : mDemolishEffect).ToChar();
    default: return active ? kRoomActiveEffect : kRoomEffect;
    }
}

// 0x692967
WallShape cTSUserToolWall::ShapeOf(Mode mode)
{
    switch (mode) {
    case kRoom: return WallShape::Room;
    case kDiagonalRoom: return WallShape::DiagonalRoom;
    case kOctagon: return WallShape::Octagon;
    default: return WallShape::Run;
    }
}

// 0x692097
uint32_t cTSUserToolWall::UnidentifiedSlot10(uint32_t a1, uint32_t a2)
{
    if (static_cast<uint8_t>(a2)) return true;
    if (!a1) return false;
    auto *const message = reinterpret_cast<cIGZMessage2Standard *>(a1);
    switch (message->GetType()) {
    // ORIGINAL-BUG: going back to a run, by either message, looks up the run's cursor but does not show it, so that the
    // room's stays (0x692143 and 0x69219c).
    case kMessageToggleOctagon:
        mBuildMode = mBuildMode == kOctagon ? kRun : kOctagon;
        if (mBuildMode == kOctagon) ReplaceCursorEffect(kRoomEffect);
        UserToolBuyBuildHelpers::EnableToolShortcuts(this, mBuildMode == kOctagon);
        mMode = mBuildMode;
        return true;
    case kMessageToggleDiagonalRoom:
        mBuildMode = mBuildMode == kDiagonalRoom ? kRun : kDiagonalRoom;
        ReplaceCursorEffect(kRoomEffect);
        if (mBuildMode == kDiagonalRoom) ReplaceCursorEffect(kRoomEffect);
        mMode = mBuildMode;
        return true;
    case kMessageSmallerOctagon:
        mOctagonSize = std::max(mOctagonSize - 1, kSmallestOctagon);
        break;
    case kMessageLargerOctagon:
        ++mOctagonSize;
        break;
    case kMessageTurn: {
        const int32_t turn = static_cast<int32_t>(message->GetData1()) > 0 ? 2 : -2;
        mOctagonFacing = (mOctagonFacing + turn + kFacings) % kFacings;
        break;
    }
    default:
        return cTSUserToolGroundCursor::UnidentifiedSlot10(a1, false);
    }
    GroundCursorPos start = PositionOf(mStart);
    UnidentifiedSlot56(&start);
    return true;
}

// 0x692b00
void cTSUserToolWall::UnidentifiedSlot11(uint32_t command)
{
    switch (static_cast<uint16_t>(command)) {
    case kCommandBuild: mMode = mBuildMode; break;
    case kCommandDemolish:
    case kCommandUnidentifiedDemolish: mMode = kDemolish; break;
    case kCommandRoom: mMode = kRoom; break;
    case kCommandDiagonalRoom: mMode = kDiagonalRoom; break;
    case kCommandOctagon: mMode = kOctagon; break;
    default: return;
    }
    ReplaceCursorEffect(EffectFor(mMode, mButtonDown));
}

void cTSUserToolWall::CommitRecords()
{
    if (mWalls) mWalls->Commit();
    if (mGround) mGround->Commit();
    if (mAwnings) mAwnings->Commit();
}

void cTSUserToolWall::ClearPreview()
{
    CommitRecords();
    RemoveAllTooltips();
    toolindicators::HideCost(this);
    toolindicators::HideDimensions(this);
}

// 0x691e3c
void cTSUserToolWall::OnDeactivateTool()
{
    cTSUserToolGroundCursor::OnDeactivateTool();
    CommitRecords();
    toolindicators::HideCost(this);
    toolindicators::HideDimensions(this);
}

// 0x691b22
void cTSUserToolWall::UnidentifiedSlot50()
{
    cTSUserToolGroundCursor::UnidentifiedSlot50();
    CommitRecords();
    mCanBuild = false;
    toolindicators::HideCost(this);
    toolindicators::HideDimensions(this);
}

// 0x6925e0
void cTSUserToolWall::UnidentifiedSlot55(GroundCursorPos *pos)
{
    const LayerVertex corner = CornerAt(VertexOf(*pos));
    if (IsSamePlace(corner, mStart)) return;
    mStart = corner;
    const GroundCursorPos place = PositionOf(corner);
    PlaceCursorEffect(&place);
}

// 0x6921e6
void cTSUserToolWall::UnidentifiedSlot56(GroundCursorPos *pos)
{
    mStart = CornerAt(VertexOf(*pos));
    const nTSWorld::WorldPoint point{pos->x, pos->y, pos->level};
    if (!mWorldDB->IsInWorldPoint(&point)) return;

    UserToolBuyBuildHelpers::EnsureLevel(this, pos->level + 1); // the walls' tops need it
    const fx::Vector3 place = OnGround(mStart);
    SpawnOneShotEffect(kPoofEffect, &place);
    ReplaceCursorEffect(EffectFor(mMode, true));
    PlaySoundKey(mMode == kDemolish ? ts2_rva_10de638 : ts2_rva_10de640);
    if (mWalls && mMode == kOctagon) { // it is there at once: its size does not come from the mouse
        ClearPreview();
        const LayerVertex position = VertexOf(*pos);
        Preview(&position, false);
    }
}

// 0x69232c
void cTSUserToolWall::UnidentifiedSlot58(GroundCursorPos *pos)
{
    if (mUnidentified4C) return;
    const LayerVertex position = VertexOf(*pos);
    const LayerVertex corner = CornerAt(position);
    const bool moved = !IsSamePlace(mLast, corner);
    const bool isFence = worldcatalog::IsKind1Or3(&mWallId) && !worldcatalog::IsKind3(&mWallId);
    if (!moved && (mMode != kDemolish || isFence)) return;

    if (mMode != kDemolish) PlaySoundKey(ts2_rva_10de648);
    else if (moved && IsWallToRemoveAt(&mWallId, corner)) PlaySoundKey(ts2_rva_10de63c);
    mLast = corner;
    if (mWalls && mMode != kOctagon) {
        ClearPreview();
        Preview(&position, false);
    }
}

// 0x6926ae
void cTSUserToolWall::UnidentifiedSlot57(void *pos)
{
    const LayerVertex position = VertexOf(*static_cast<const GroundCursorPos *>(pos));
    if (mWalls && mCanBuild) {
        if (mLastMode != kDemolish && !worldcatalog::IsKind1Or3(&mWallId) && !worldcatalog::IsKind2(&mWallId)) {
            CommitRecords();
            mLast = CornerAt(position);
            Preview(&position, true);
        }
        SetCursor(kCursorBusy);
        if (!mWalls->mWalls.empty()) PushRecords();
        else mWalls->PostWorldChangedMessage(true);
        RemoveAllTooltips();
        SetCursor(kCursorArrow);
    } else if (mWalls) {
        if (mTooExpensive) {
            ShowErrorTooltip(false);
            mTooExpensive = false;
        }
        mWalls->Commit();
        mWalls->PostWorldChangedMessage(true);
        mGround->Commit();
        mAwnings->Commit();
    }
    mStart = CornerAt(position);
    mLast = {};
    ReplaceCursorEffect(EffectFor(mMode, false));
    toolindicators::HideCost(this);
    toolindicators::HideDimensions(this);
}

// Hands what was built to the undo manager and starts new records.
void cTSUserToolWall::PushRecords()
{
    if (mGround) UserToolBuyBuildHelpers::AddPreChild(mWalls.Get(), mGround.Get());
    if (mAwnings) UserToolBuyBuildHelpers::AddMidChild(mWalls.Get(), mAwnings.Get());
    PushUndoable(mWalls.Get());
    undorecords::Renew(mWalls, mUndoManager);
    undorecords::Renew(mGround, mUndoManager);
    undorecords::Renew(mAwnings, mUndoManager);

    const fx::Vector3 place = OnGround(mStart);
    SpawnOneShotEffect(kPoofEffect, &place);
    PlaySoundKey(ts2_rva_10de644);
}

// Two opposite corners of the octagon round the start. With an odd size the far side is one tile further out.
void cTSUserToolWall::OctagonCorners(LayerVertex *from, LayerVertex *to) const
{
    float fromX = 1.0f;
    float fromY = -1.0f;
    switch (mOctagonFacing) {
    case 2: fromY = 1.0f; break;
    case 4: fromX = -1.0f; fromY = 1.0f; break;
    case 6: fromX = -1.0f; break;
    }
    const auto nearHalf = static_cast<float>(mOctagonSize / 2);
    const auto farHalf = static_cast<float>(mOctagonSize / 2 + mOctagonSize % 2);
    *from = {mStart.x + fromX * nearHalf, mStart.y + fromY * nearHalf, mStart.level};
    *to = {mStart.x - fromX * farHalf, mStart.y - fromY * farHalf, mStart.level};
}

// 0x691b64
void cTSUserToolWall::Preview(const LayerVertex *position, bool lastMode)
{
    LayerVertex end;
    ObjectPlacement::SnapState faults;
    const Mode mode = lastMode ? mLastMode : mMode;
    if (mode == kDemolish) {
        mCanBuild = wallplacement::RemoveWalls(&mStart, position, RemovedKindOf(&mWallId), &end, mWalls.Get(),
                                               mAwnings.Get(), &faults, kWithWallTool);
    } else {
        LayerVertex from = mStart;
        LayerVertex to = *position;
        if (mode == kOctagon) OctagonCorners(&from, &to);
        mCanBuild = wallplacement::PlaceWalls(&from, &to, &mWallId, ShapeOf(mode), &end, mWalls.Get(), mGround.Get(),
                                              mAwnings.Get(), &faults);
    }
    mLastMode = mode;

    if (!faults.Reports().empty()) {
        const int32_t worst = faults.Reports().begin()->Code();
        if (worst != wallplacement::kNothingThere && worst != wallplacement::kAlreadyBuilt)
            UserToolBuyBuildHelpers::ShowSnapErrors(this, &faults, true);
    }
    const GroundCursorPos endPosition = PositionOf(end);
    PlaceCursorEffect(&endPosition);

    if (mode == kRun || mode == kRoom || mode == kDiagonalRoom) {
        const LayerVertex corner = CornerAt(mStart);
        const bool diagonal = mode == kDiagonalRoom || (mode == kRun && end.x != corner.x && end.y != corner.y);
        toolindicators::ShowRectangle(this, static_cast<int32_t>(end.x), static_cast<int32_t>(end.y),
                                      static_cast<int32_t>(corner.x), static_cast<int32_t>(corner.y), diagonal);
    }
    const int32_t groundCost = mGround->GetTotalCost();
    const int32_t cost = groundCost + mWalls->GetTotalCost();
    toolindicators::ShowCost(this, cost);
    mTooExpensive = !UserToolBuyBuildHelpers::CanAfford(cost);
    if (mTooExpensive) mCanBuild = false;
}

// 0x691e77
bool __cdecl cTSUserToolWall::HasFenceAt(const LayerVertex *vertex)
{
    constexpr int32_t kWallGraph = 7; // of all walls and fences with a pattern

    nTSWorld::cIPartitionManager *const partitions = worldsvc::GetWorldDB()->GetPartitions();
    nTSWorld::cIWallVertex *const node = partitions->GraphForKind(kWallGraph)->FindVertex(&vertex->x);
    if (!node) return false;
    nTSWorld::cIWallEdge *const first = node->FirstEdge();
    nTSWorld::cIWallEdge *edge = first;
    do {
        const float *const other = edge->DestVertex()->Position();
        const worldstructure::WallSegment wall{*vertex, *reinterpret_cast<const LayerVertex *>(other)};
        const uint32_t wallId = partitions->GetWallId(&wall);
        if (worldcatalog::IsKind1Or3(&wallId)) return true;
        edge = edge->OnextC();
    } while (edge != first);
    return false;
}
