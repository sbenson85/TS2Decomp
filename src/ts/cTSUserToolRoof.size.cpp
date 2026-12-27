// The roof tool (src/ts/cTSUserToolRoof.h): the class itself, the cursor and the drag. Built for size, as the original is.
#include "ts/cTSUserToolRoof.h"

#include "compgeom/CompGeom.h"
#include "game/owned.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters.h"    // GZCOM, GetWorldDB
#include "rz/StaticGetters2.h"   // GetCachedSingletonB
#include "rz/cIGZVariant.h"
#include "sg/SgSystemService.h"
#include "sg/cSceneManager.h"
#include "ts/UndoRecords.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cITSProductBuildStructures.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSUserToolAwningParts.h" // PlayToolSound
#include "ts/cTSUserToolWallFloorIndicators.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSWinSceneGraph.h"
#include "world/RoofHelpers.h"
#include "world/WallPlacementShapes.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/cPartitionManager.h"
#include "world/cWorldRoof.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

// The sounds' keys (.bss, filled by src/app/StaticInit.cpp).
TS2_OWNED_STATIC(uint32_t, 10de610); // ui_build_roof_mdown
TS2_OWNED_STATIC(uint32_t, 10de614); // ui_build_roof_mup

using nGZCompGeom::Vec3;
using nTSWorld::cIWorldDB;
using nTSWorld::cIWorldRoof;
using nTSWorld::LayerVertex;

namespace {

// cIGZMessage2's types.
constexpr uint32_t kTurnMessage = 0xacb3a629;
constexpr uint32_t kGiveUpMessage = 0xecb3fb43;

constexpr uint32_t kTransformNodeClass = 0x65246462;
constexpr uint32_t kShapeRefNodeClass = 0x65245517;
constexpr char kPreviewLayer[] = "Props";

constexpr char kPoofEffect[] = "build_mode_tool_poof";

constexpr uint32_t kCursorArrow = 1;
constexpr uint32_t kCursorTurn = 0x1b;
constexpr int32_t kTurnDistance = 16; // how far the mouse has to go, in pixels along both axes together

constexpr uint32_t kAllWallsChanged = 2; // cIPartitionManager::RepostWalls

cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

nTSSG::cISceneManager *SceneManager() { return static_cast<nTSSG::cISceneManager *>(nTSSG::GetCachedSceneManager()); }

fx::Vector3 OnGround(const LayerVertex &position)
{
    fx::Vector3 ground;
    worldmath::WithGroundHeight(&ground.x, &position.x);
    return ground;
}

LayerVertex GridCornerOf(const GroundCursorPos &position)
{
    LayerVertex corner;
    worldmath::RoundPositionDown(&corner.x, &position.x);
    return corner;
}

template <class Record> void ShutDown(cRZAutoRefCount<Record> &record)
{
    if (!record) return;
    record->Shutdown();
    record = nullptr;
}

} // namespace

// 0x6a0e40
cTSUserToolRoof::cTSUserToolRoof() = default;

// 0x6a0f29
cTSUserToolRoof::~cTSUserToolRoof() noexcept = default;

// 0x6a273b
cIGZUnknown *__cdecl cTSUserToolRoof::Create() { return new cTSUserToolRoof; }

// 0x6a27a1
bool cTSUserToolRoof::Init(uint32_t a1)
{
    cTSUserToolBuyBuild::Init(a1);
    const uint32_t id = *reinterpret_cast<cIGZVariant *>(a1)->AsUint32Ref();
    mKind = mDrawnKind = mNextKind = static_cast<Kind>(id);
    // ORIGINAL-BUG: 0x6a27e8 does not check that the catalogue has the product.
    auto *const product = static_cast<cITSProductRoof *>(TSGlobals()->GetCatalog()->FindRoof(id));
    if (IsDormer()) {
        ReplaceCursorEffect(product->GetDefaultRoofPatternName()); // of a dormer it is the effect's name
        UserToolBuyBuildHelpers::EnableToolShortcuts(this, true);
        const fx::Vector3 position{0.0f, DormerHalfWidth(), 0.0f};
        SetCursorEffectPosition(&position);
    } else {
        ReplaceCursorEffect("roofDrawCreate"); // a greenhouse gets its own when the mode is set or a drag starts
        if (mKind == Kind::kMansard) mFloorPattern = {product->GetRoofFloorPatternName()};
    }

    GZCOM()->GetClassObject(kTransformNodeClass, nGZSceneGraph::cITransformNode::kIid, mPreviewRoot.AsPPVoid());
    GZCOM()->GetClassObject(kShapeRefNodeClass, nGZSceneGraph::cIShapeRefNode::kIid, mPreviewNode.AsPPVoid());
    SceneManager()->AddChildNode(mPreviewRoot.Get(), mPreviewNode.Get());
    mPreviewNode->AddLayer(kPreviewLayer);

    if (!mRoofRecord) undorecords::Renew(mRoofRecord, mUndoManager);
    if (!mRemovedWalls) undorecords::Renew(mRemovedWalls, mUndoManager);
    if (!mBuiltWalls) undorecords::Renew(mBuiltWalls, mUndoManager);

    if (auto *const world = static_cast<cIWorldDB *>(GetWorldDB())) {
        mRoofs = static_cast<cIWorldRoof *>(world->GetRoofs());
        mPitch = mRoofs->GetPitch();
    }
    switch (mKind) {
    case Kind::kConical:
    case Kind::kConical2:
    case Kind::kOctagonal:
    case Kind::kOctagonal2:
    case Kind::kOctagonal3:
    case Kind::kHippedPagoda:
    case Kind::kPagoda:
    case Kind::kHalfPagoda:
    case Kind::kDiagonalHippedPagoda:
    case Kind::kDiagonalPagoda:
    case Kind::kDiagonalHalfPagoda:
    case Kind::kOctagonalPagoda: mPitch = product->GetSlope(); break;
    default: break;
    }

    mPreviousView = Toolbar()->View();
    Toolbar()->SetView(kRoofView);
    return true;
}

// 0x6a86b3
bool cTSUserToolRoof::Shutdown()
{
    UserToolBuyBuildHelpers::EnableToolShortcuts(this, false);
    ShutDown(mRoofRecord);
    ShutDown(mRemovedWalls);
    ShutDown(mBuiltWalls);
    if (Toolbar()->View() == kRoofView && mPreviousView != kRoofView) Toolbar()->SetView(mPreviousView);
    RemoveAllTooltips();
    cTSUserToolGroundCursor::Shutdown();
    return true;
}

// 0x6a2ed3: `a1` is a cIGZMessage2.
uint32_t cTSUserToolRoof::UnidentifiedSlot10(uint32_t a1, uint32_t a2)
{
    if (static_cast<uint8_t>(a2)) return 1;
    auto *const message = reinterpret_cast<cIGZMessage2 *>(a1);
    if (!message) return 0;
    switch (message->GetType()) {
    case kTurnMessage:
        // Both keys turn it the same way: 0x6a2f79 reads which one it was and does nothing with it.
        if (IsDormer()) TurnDormer(2);
        return 1;
    case kGiveUpMessage: UnidentifiedSlot50(); return 1;
    default: return cTSUserToolBuyBuild::UnidentifiedSlot10(a1, 0);
    }
}

// 0x6a87b4
void cTSUserToolRoof::UnidentifiedSlot11(uint32_t a1)
{
    enum : uint16_t { kBuild = 1, kRemove = 2, kBuildDiagonal = 3, kSetPitch = 5 };
    if (IsDormer() || mUnidentified4C) return;
    const int32_t mouse[] = {mLastMouseX, mLastMouseY};
    Kind kind = mKind;
    switch (static_cast<uint16_t>(a1)) {
    case kBuild:
        mMode = Mode::kBuild;
        ShowBuildCursor(mButtonDown);
        PlaceCursorAt(mCorner);
        break;
    case kRemove:
        mMode = Mode::kRemove;
        ShowRemoveCursor(mButtonDown);
        PlaceCursorOnRoof(mouse);
        break;
    case kBuildDiagonal: kind = DiagonalKindOf(mKind); break;
    case kSetPitch:
        mMode = Mode::kSetPitch;
        ShowRemoveCursor(mButtonDown);
        PlaceCursorOnRoof(mouse);
        break;
    default: return;
    }
    mNextKind = kind;
    if (!mIsDragging) mDrawnKind = kind;
}

// 0x6a2770
uint32_t cTSUserToolRoof::UnidentifiedSlot15() { return kClassId; }

// 0x6a22cc
void cTSUserToolRoof::OnDeactivateTool()
{
    cTSUserToolGroundCursor::OnDeactivateTool();
    if (mRoofRecord) mRoofRecord->Commit();
    if (mRemovedWalls) mRemovedWalls->Commit();
    if (mBuiltWalls) mBuiltWalls->Commit();
}

// 0x6a0ff8
void cTSUserToolRoof::UnidentifiedSlot50()
{
    UserToolBuyBuildHelpers::EnableToolShortcuts(this, false);
    toolindicators::HideCost(this);
    toolindicators::HideDimensions(this);
    if (IsDormer()) {
        HideCursorEffect();
    } else if (mPreviewShape) {
        ClearPreview();
        if (mMode == Mode::kBuild) ShowBuildCursor(false);
        if (mMode == Mode::kRemove) ShowRemoveCursor(false);
    }
}

// ==== the mouse ====

// 0x6a6fa9
void cTSUserToolRoof::OnEventDown(const int32_t *pos)
{
    cTSUserToolGroundCursor::OnEventDown(pos);
    mTurnedAt[0] = pos[0];
    mTurnedAt[1] = pos[1];
}

// 0x6a6fcd
void cTSUserToolRoof::OnEventUp(const int32_t *pos)
{
    if (IsDormer()) {
        SetCursor(kCursorArrow);
        if (mWasTurned) {
            mWasTurned = false;
        } else if (!IsCursorEffectHidden() && PlaceDormer()) {
            PushChange();
        }
    } else if (!FinishDrag(pos)) {
        return;
    }
    cTSUserToolGroundCursor::OnEventUp(pos);
}

// 0x6a777a
void cTSUserToolRoof::OnEventMove(const int32_t *pos)
{
    cTSUserToolGroundCursor::OnEventMove(pos);
    if (IsDormer() && mButtonDown && !IsCursorEffectHidden()) {
        const int32_t x = pos[0] - mTurnedAt[0];
        const int32_t y = pos[1] - mTurnedAt[1];
        if (std::abs(x) + std::abs(y) <= kTurnDistance) return;
        SetCursor(kCursorTurn);
        // To the right it turns one way, to the left the other.
        const bool isToTheRight = x > 0 || (x == 0 && y < 0);
        TurnDormer(isToTheRight ? 2 : 6);
        mTurnedAt[0] = pos[0];
        mTurnedAt[1] = pos[1];
        mWasTurned = true;
        return;
    }
    if (mMode == Mode::kRemove) PlaceCursorOnRoof(pos);
}

// 0x6a7678
void cTSUserToolRoof::UnidentifiedSlot55(GroundCursorPos *pos)
{
    mCorner = GridCornerOf(*pos);
    if (IsDormer()) {
        const fx::Vector3 position = DormerPosition();
        SetCursorEffectPosition(&position);
    } else {
        PlaceCursorAt(mCorner);
    }
}

// 0x6a73ea
void cTSUserToolRoof::UnidentifiedSlot56(GroundCursorPos *pos)
{
    mStart = GridCornerOf(*pos);
    mDragMode = mMode;
    if (!IsDormer() && mMode != Mode::kRemove) {
        const fx::Vector3 ground = OnGround(mStart);
        const float translation[] = {0.0f, 0.0f, ground.z};
        mPreviewRoot->SetTranslation(translation);
        SpawnOneShotEffect(kPoofEffect, &ground);
        toolparts::PlayToolSound(ts2_rva_10de610);
        if (mMode == Mode::kBuild) {
            GZCOM()->GetClassObject(nGZSceneGraph::cShape::kClassId, nGZSceneGraph::cIShape::kIid,
                                    mPreviewShape.AsPPVoid());
            // ORIGINAL-BUG: the node keeps the shape of every drag (0x6a74e4); nothing takes the empty ones away.
            mPreviewNode->AddShape(mPreviewShape.Get());
            ShowBuildCursor(true);
        }
    }
    mIsDragging = true;
}

// 0x6a7a6d
void cTSUserToolRoof::UnidentifiedSlot57(void *)
{
    if (mDragMode == Mode::kBuild) HidePreview();
    mIsDragging = false;
    mDrawnKind = mNextKind;
}

// 0x6a751f
void cTSUserToolRoof::UnidentifiedSlot58(GroundCursorPos *pos)
{
    mCorner = GridCornerOf(*pos);
    if (IsDormer()) return;
    LayerVertex end = mCorner;
    if (IsDiagonal(mKind)) {
        const LayerVertex position{pos->x, pos->y, pos->level};
        wallplacement::SnapToDiagonal(&end, &position, &mStart);
    }
    if (mEnd.level == end.level && nGZCompGeom::NearlyEqual(mEnd.x, end.x) &&
        nGZCompGeom::NearlyEqual(mEnd.y, end.y)) {
        return;
    }
    mEnd = end;
    PlaceCursorAt({end.x, end.y, mStart.level});
    if (mDragMode != Mode::kBuild) return;
    if (CanBuild(false)) {
        ShowPreview();
    } else {
        ClearPreview();
    }
}

// ==== the cursor ====

bool cTSUserToolRoof::IsDormer() const { return roofplacement::IsDormer(static_cast<int32_t>(mKind)); }

float cTSUserToolRoof::DormerHalfWidth() const
{
    const int32_t size = (static_cast<int32_t>(mKind) - static_cast<int32_t>(Kind::kFirstGableDormer)) % 3;
    return static_cast<float>(size + 1) * 0.5f;
}

void cTSUserToolRoof::ShowBuildCursor(bool isButtonDown)
{
    if (IsGreenhouse(mDrawnKind)) {
        ReplaceCursorEffect(isButtonDown ? "glassRoofDrawCreateActive" : "glassRoofDrawCreate");
    } else {
        ReplaceCursorEffect(isButtonDown ? "roofDrawCreateActive" : "roofDrawCreate");
    }
}

void cTSUserToolRoof::ShowRemoveCursor(bool isButtonDown)
{
    ReplaceCursorEffect(isButtonDown ? "roofDrawDemolishActive" : "roofDrawDemolish");
}

void cTSUserToolRoof::PlaceCursorAt(const LayerVertex &position)
{
    const GroundCursorPos cursor{position.x, position.y, position.level};
    PlaceCursorEffect(&cursor);
}

void cTSUserToolRoof::PlaceCursorOnRoof(const int32_t *pos)
{
    fx::Vector3 point;
    if (PickRoof(pos, &point) != kNoRoof) SetCursorEffectPosition(&point);
}

fx::Vector3 cTSUserToolRoof::DormerPosition() const
{
    const fx::Vector3 ground = OnGround(mCorner);
    Vec3 offset;
    roofplacement::OffsetAcross(&offset, mDirection, DormerHalfWidth());
    return {ground.x + offset.x, ground.y + offset.y, ground.z + offset.z};
}

void cTSUserToolRoof::TurnDormer(int32_t eighths)
{
    mDirection = (mDirection + eighths) % 8;
    const float halfAngle = roofplacement::AngleOf(mDirection) * 0.5f;
    const float rotation[] = {0.0f, 0.0f, static_cast<float>(std::sin(static_cast<double>(halfAngle))),
                              static_cast<float>(std::cos(static_cast<double>(halfAngle)))};
    const fx::Vector3 position = DormerPosition();
    SetCursorEffectPosition(&position);
    SetCursorEffectRotation(rotation);
}

// 0x6a7f5f
int32_t cTSUserToolRoof::PickRoof(const int32_t *pos, fx::Vector3 *point)
{
    return mSceneGraphWin->PickRoof(pos[0], pos[1], &point->x, nullptr);
}

// ==== the drag's outcome ====

cTSUserToolRoof::Area cTSUserToolRoof::DragArea() const
{
    return {std::min(mStart.x, mEnd.x), std::min(mStart.y, mEnd.y), std::max(mStart.x, mEnd.x),
            std::max(mStart.y, mEnd.y)};
}

bool cTSUserToolRoof::FinishDrag(const int32_t *pos)
{
    switch (mDragMode) {
    case Mode::kBuild:
        toolindicators::HideCost(this);
        toolindicators::HideDimensions(this);
        ClearPreview();
        if (mUnidentified4C || !CanBuild(true)) {
            mEnd = LayerVertex{};
            mPreviewShape = nullptr;
            return true;
        }
        if (!UserToolBuyBuildHelpers::CanAfford(mCost)) {
            ShowErrorTooltip(false);
            return false;
        }
        BuildRoof();
        ShowPoof(OnGround(mStart));
        mPreviewShape = nullptr;
        break;
    case Mode::kRemove: {
        fx::Vector3 point;
        const int32_t roofId = PickRoof(pos, &point);
        if (roofId == kNoRoof) break;
        ShowPoof(point);
        if (!RemoveRoofAt(roofId, point)) return false;
        break;
    }
    case Mode::kSetPitch: {
        float pitch = 0.0f;
        fx::Vector3 point;
        if (!Toolbar()->UnidentifiedB0(&pitch)) break;
        const int32_t roofId = PickRoof(pos, &point);
        if (roofId == kNoRoof) break;
        ShowPoof(point);
        if (!HasOwnPitch(roofId)) break;
        cIWorldDB *const world = worldsvc::GetWorldDB();
        static_cast<cIWorldRoof *>(world->GetRoofs())->SetRoofPitch(roofId, pitch);
        static_cast<nTSWorld::cIPartitionManager *>(world->GetPartitions())->RepostWalls(kAllWallsChanged);
        return false;
    }
    }
    PushChange();
    return true;
}

// The round roofs' slope and the mansard's are fixed. (The dome is not among them.)
bool cTSUserToolRoof::HasOwnPitch(int32_t roofId)
{
    auto *const roofs = static_cast<cIWorldRoof *>(worldsvc::GetWorldDB()->GetRoofs());
    switch (static_cast<RoofType>(roofs->GetRoof(roofId)->mType)) {
    case RoofType::kConical:
    case RoofType::kOctagonal:
    case RoofType::kOctagonalPagoda:
    case RoofType::kMansard: return false;
    default: return true;
    }
}

void cTSUserToolRoof::PushChange()
{
    mEnd = LayerVertex{};
    if (mRoofRecord) {
        if (mRemovedWalls) UserToolBuyBuildHelpers::AddPreChild(mRoofRecord.Get(), mRemovedWalls.Get());
        if (mBuiltWalls) UserToolBuyBuildHelpers::AddPostChild(mRoofRecord.Get(), mBuiltWalls.Get());
        PushUndoable(mRoofRecord.Get());
        undorecords::Renew(mRoofRecord, mUndoManager);
        undorecords::Renew(mRemovedWalls, mUndoManager);
        undorecords::Renew(mBuiltWalls, mUndoManager);
    }
    if (IsDormer()) return;
    // ORIGINAL-BUG: 0x6a714c gives the greenhouses the cursor that builds when they are removing too.
    if (mMode == Mode::kBuild || (mMode == Mode::kRemove && IsGreenhouse(mDrawnKind))) {
        ShowBuildCursor(false);
    } else if (mMode == Mode::kRemove) {
        ShowRemoveCursor(false);
    }
}

void cTSUserToolRoof::ShowPoof(const fx::Vector3 &position)
{
    SpawnOneShotEffect(kPoofEffect, &position);
    toolparts::PlayToolSound(ts2_rva_10de614);
}
