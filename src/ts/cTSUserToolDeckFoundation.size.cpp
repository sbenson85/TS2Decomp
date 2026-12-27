// The deck foundation tool (src/ts/cTSUserToolDeckFoundation.h). Built for size, as the original is.
#include "ts/cTSUserToolDeckFoundation.h"

#include "compgeom/CompGeom.h"
#include "game/owned.h"
#include "gz/cHitTrackPlayerServices.h" // GetCachedSoundSystem
#include "gz/cIGZCOM.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters.h"    // GZCOM
#include "rz/StaticGetters2.h"   // GetCachedSingletonB
#include "rz/cIGZVariant.h"
#include "sg/SGUtilities.h"
#include "sg/SgSystemService.h"
#include "sg/cFloor.h"
#include "sg/cFloorManager.h"
#include "sg/cGeometryNode.h"
#include "sg/cITSSGSystem.h"
#include "sg/cIndexedMeshBuilder.h"
#include "sg/cSceneManager.h"
#include "ts/UndoRecords.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cTSUserToolWallFloorIndicators.h"
#include "ts/cITSProductPartition.h"
#include "ts/cTSCatalog.h"
#include "ui/cTSMainToolbar.h"
#include "world/WorldIterators.h"
#include "world/WorldService.h"
#include "world/WorldStructureQueries.h"

#include <algorithm>
#include <cmath>
#include <utility>

// The sounds' keys (.bss, filled by src/app/StaticInit.cpp).
TS2_OWNED_STATIC(uint32_t, 10de5ec); // ui_build_deck_mdown
TS2_OWNED_STATIC(uint32_t, 10de5f0); // ui_build_deck_mup
TS2_OWNED_STATIC(uint32_t, 10de5f4); // ui_build_deck_section
TS2_OWNED_STATIC(uint32_t, 10de608); // ui_build_pool_mdown
TS2_OWNED_STATIC(uint32_t, 10de60c); // ui_build_pool_mup

using nGZCompGeom::Vec3;
using nGZSceneGraph::cIGeometryNode;
using nGZSceneGraph::cIIndexedMeshBuilder;
using nTSWorld::LayerVertex;
using nTSWorld::WorldTile;

namespace {

constexpr uint32_t kDiagonalVariant = 1;

constexpr uint32_t kShapeRefNodeClass = 0x65245517;
constexpr uint32_t kGeometryNodeClass = 0x7ba3838c;
constexpr uint32_t kIndexedMeshBuilderClass = 0x9bffc10d;

constexpr char kPoofEffect[] = "build_mode_tool_poof";
constexpr uint32_t kPlaySoundEvent = 1; // cIGZSndSys::PostEvent

// The materials of the floor in the area and of the box over it.
constexpr char kFineFloor[] = "tileShaderMayLevel";
constexpr char kFaultyFloor[] = "tileShaderMayNotLevel";
constexpr char kFineBox[] = "DeckFoundationPreviewPlaceable";
constexpr char kFaultyBox[] = "DeckFoundationPreviewNotPlaceable";
constexpr float kStageHeight = 0.75f;
constexpr float kBoxClearance = 0.02f; // the box ends a little over the deck

cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

nTSSG::cIFloorManager *FloorManager()
{
    auto *const system = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService());
    return static_cast<nTSSG::cIFloorManager *>(system->GetFloorManager());
}

nTSSG::cISceneManager *SceneManager() { return static_cast<nTSSG::cISceneManager *>(nTSSG::GetCachedSceneManager()); }

void PlaySound(uint32_t key)
{
    if (cIGZSndSys *const sound = GetCachedSoundSystem()) sound->PostEvent(kPlaySoundEvent, key, 0, 0, 0);
}

// ---- cTSUserToolBuyBuild's own helpers for the indicators at the cursor (the scene window's) ----

void HideCost(cTSUserToolBuyBuild *tool) { toolindicators::HideCost(tool); }

void HideDimensions(cTSUserToolBuyBuild *tool) { toolindicators::HideDimensions(tool); }

void ShowCost(cTSUserToolBuyBuild *tool, int32_t cost) { toolindicators::ShowCost(tool, cost); }

void ShowDimensions(cTSUserToolBuyBuild *tool, int32_t x1, int32_t y1, int32_t x2, int32_t y2, bool isDiagonal)
{
    toolindicators::ShowRectangle(tool, x1, y1, x2, y2, isDiagonal);
}

// ---- positions ----

worlditer::TileCoord TileOf(const LayerVertex &position)
{
    int32_t tile[3];
    worldmath::PositionToTile(tile, &position.x);
    return {tile[0], tile[1], tile[2]};
}

Vec3 OnGround(const LayerVertex &position)
{
    Vec3 ground;
    worldmath::WithGroundHeight(&ground.x, &position.x);
    return ground;
}

fx::Vector3 EffectPosition(const LayerVertex &position)
{
    const Vec3 ground = OnGround(position);
    return {ground.x, ground.y, ground.z};
}

GroundCursorPos CursorAt(const LayerVertex &position) { return {position.x, position.y, position.level}; }

bool IsInWorld(const worldmath::TileQuadrant &tile)
{
    nTSWorld::WorldPoint centre;
    worldmath::QuadrantCentre(&centre.x, &tile);
    return worldsvc::GetWorldDB()->IsInWorldPoint(&centre);
}

} // namespace

// ==== the class ====

// 0x693344
cTSUserToolDeckFoundation::cTSUserToolDeckFoundation() = default;

// 0x6934a4
cTSUserToolDeckFoundation::~cTSUserToolDeckFoundation() noexcept = default;

// 0x693eb7
cIGZUnknown *__cdecl cTSUserToolDeckFoundation::Create() { return new cTSUserToolDeckFoundation; }

// 0x693f48
bool cTSUserToolDeckFoundation::Init(uint32_t a1)
{
    cTSUserToolBuyBuild::Init(a1);
    mProduct = *reinterpret_cast<cIGZVariant *>(a1)->AsUint32Ref();
    // ORIGINAL-BUG: 0x693f7e does not check that the catalogue has the product.
    auto *const product =
        static_cast<cITSProductDeckFoundation *>(TSGlobals()->GetCatalog()->FindDeckFoundation(mProduct));

    mDeckId = product->GetDeckFoundationId();
    mKind = product->GetKind();
    mVariant = product->GetVariant();
    mShape = mVariant == kDiagonalVariant ? Shape::kDiagonal : Shape::kRectangle;
    mWallStyle = product->GetWallStyleId();
    mFloorPattern = product->GetFloorPatternName();
    mSupportGuid = product->GetSupportObjectGuid();
    mUpperSupportGuid = product->GetUpperSupportObjectGuid();
    mSupportSpacing = product->GetSupportSpacing();
    const uint32_t layout = product->GetSupportLayout();
    mIsFloodFilled = (layout & SupportLayout::kFloodFill) != 0;
    mIsEdgeFilled = (layout & SupportLayout::kEdgeFill) != 0;
    mHasCornerSupports = (layout & SupportLayout::kCorners) != 0;
    mIsFoundation = mKind == DeckKind::Foundation;
    mIsPool = mKind == DeckKind::Pool;
    mIsStage = mKind == DeckKind::Stage;

    mWantedMode = mMode = Mode::kBuild;
    mIsDragging = false;
    mMayPlace = false;
    SetEffectNames();
    SetCursorOf(false);
    UpdateMode();

    if (!mWallRecord) undorecords::Renew(mWallRecord, mUndoManager);
    if (!mDeckRecord) undorecords::Renew(mDeckRecord, mUndoManager);
    return true;
}

// 0x697d28
bool cTSUserToolDeckFoundation::Shutdown()
{
    if (mWallRecord) {
        mWallRecord->Shutdown();
        mWallRecord = nullptr;
    }
    if (mDeckRecord) {
        mDeckRecord->Shutdown();
        mDeckRecord = nullptr;
    }
    return cTSUserToolGroundCursor::Shutdown();
}

// 0x697dd8
void cTSUserToolDeckFoundation::UnidentifiedSlot11(uint32_t a1)
{
    const auto number = static_cast<uint16_t>(a1);
    if (number >= 1 && number <= 4) mWantedMode = static_cast<Mode>(number - 1);
    if (!mIsDragging) UpdateMode();
}

// 0x693eec
uint32_t cTSUserToolDeckFoundation::UnidentifiedSlot15() { return kClassId; }

// 0x693651
void cTSUserToolDeckFoundation::OnActivateTool()
{
    cTSUserToolGroundCursor::OnActivateTool();
    if (mPreviewNode) return;
    GZCOM()->GetClassObject(nGZSceneGraph::cShape::kClassId, nGZSceneGraph::cIShape::kIid, mPreviewShape.AsPPVoid());
    GZCOM()->GetClassObject(kShapeRefNodeClass, nGZSceneGraph::cIShapeRefNode::kIid, mPreviewNode.AsPPVoid());
    mPreviewNode->AddShape(mPreviewShape.Get());
    SceneManager()->AddNode(mPreviewNode.Get());
}

// 0x693da4
void cTSUserToolDeckFoundation::OnDeactivateTool()
{
    cTSUserToolGroundCursor::OnDeactivateTool();
    CommitRecords();
    if (mPreviewNode) {
        ClearPreviewShape();
        SceneManager()->RemoveNode(mPreviewNode.Get());
        mPreviewNode->RemoveShape(mPreviewShape.Get());
        mPreviewNode = nullptr;
        mPreviewShape = nullptr;
    }
    ClearMarks();
    HideFeedback();
}

// 0x6935db
void cTSUserToolDeckFoundation::UnidentifiedSlot50()
{
    mMayPlace = false;
    CommitRecords();
    ClearMarks();
    HideFeedback();
    FinishDrag();
    ClearPreviewShape();
}

// 0x6968e9
void cTSUserToolDeckFoundation::UnidentifiedSlot55(GroundCursorPos *pos)
{
    GroundCursorPos corner;
    worldmath::RoundPositionDown(&corner.x, &pos->x);
    PlaceCursorEffect(&corner);
}

// 0x696698
void cTSUserToolDeckFoundation::UnidentifiedSlot56(GroundCursorPos *pos)
{
    GroundCursorPos corner;
    worldmath::RoundPositionDown(&corner.x, &pos->x);
    StartDrag(&corner);

    const fx::Vector3 ground = EffectPosition({corner.x, corner.y, corner.level});
    SpawnOneShotEffect(kPoofEffect, &ground);
    PlaySound(mIsPool ? ts2_rva_10de608 : ts2_rva_10de5ec);
    SetCursorOf(true);
}

// 0x696910
void cTSUserToolDeckFoundation::UnidentifiedSlot57(void *sub)
{
    if (mUnidentified4C) return;
    if (IsShapeKnown()) {
        HideFeedback();
        ClearMarks();
        ClearPreviewShape();
        if (mMayPlace) {
            if (IsBuilding()) {
                Build();
            } else {
                Remove();
            }
        } else if (!mCanAfford) {
            ShowErrorTooltip(false);
        }
        FinishDrag();
    }

    SetCursorOf(false);
    const LayerVertex end = SnapToGrid(static_cast<const GroundCursorPos *>(sub));
    const fx::Vector3 ground = EffectPosition(end);
    SpawnOneShotEffect(kPoofEffect, &ground);
    if (mMayPlace) PlaySound(mIsPool ? ts2_rva_10de60c : ts2_rva_10de5f0);
    const GroundCursorPos cursor = CursorAt(end);
    PlaceCursorEffect(&cursor);
}

// 0x69676c
void cTSUserToolDeckFoundation::UnidentifiedSlot58(GroundCursorPos *pos)
{
    if (mUnidentified4C) return;
    const LayerVertex end = SnapToGrid(pos);
    const bool isSame = end.level == mLastCursor.level && nGZCompGeom::NearlyEqual(end.x, mLastCursor.x) &&
                        nGZCompGeom::NearlyEqual(end.y, mLastCursor.y);
    if (!isSame && !mIsPool) {
        PlaySound(ts2_rva_10de5f4);
        mLastCursor = end;
    }
    if (IsShapeKnown()) mMayPlace = UpdateArea(&end);
    const GroundCursorPos cursor = CursorAt(end);
    PlaceCursorEffect(&cursor);
}

// ==== the drag ====

// 0x69795b
void cTSUserToolDeckFoundation::SetEffectNames()
{
    // By whether the button is down, then building or removing.
    static constexpr const char *kDeckEffects[2][2] = {{"deckDrawCreate", "deckDrawDemolish"},
                                                       {"deckDrawCreateActive", "deckDrawDemolishActive"}};
    static constexpr const char *kPoolEffects[2][2] = {{"poolDrawCreate", "poolDrawDemolish"},
                                                       {"poolDrawCreateActive", "poolDrawDemolishActive"}};
    const auto &names = mIsPool ? kPoolEffects : kDeckEffects;
    for (const int down : {0, 1}) {
        for (int mode = 0; mode < 4; ++mode) mCursorEffects[down][mode] = names[down][mode % 2];
    }
}

void cTSUserToolDeckFoundation::SetCursorOf(bool isButtonDown)
{
    ReplaceCursorEffect(mCursorEffects[isButtonDown][static_cast<uint32_t>(mMode)].ToChar());
}

// 0x697e2d
void cTSUserToolDeckFoundation::UpdateMode()
{
    mMode = mWantedMode;
    SetCursorOf(mButtonDown);
}

nTSWorld::LayerVertex cTSUserToolDeckFoundation::SnapToGrid(const GroundCursorPos *position) const
{
    LayerVertex snapped;
    if (IsDiagonal()) {
        const LayerVertex cursor{position->x, position->y, position->level};
        wallplacement::SnapToDiagonal(&snapped, &cursor, &mDragStart);
    } else {
        worldmath::RoundPositionDown(&snapped.x, &position->x);
    }
    return snapped;
}

// 0x697d61
void cTSUserToolDeckFoundation::StartDrag(const GroundCursorPos *start)
{
    mIsDragging = true;
    mDragStart = {start->x, start->y, start->level};
    if (!IsUpward() && !mIsStage && mDragStart.level > 0) --mDragStart.level;
    mElevation = deckfoundation::DeckElevation(&mDragStart, mKind);
    UserToolBuyBuildHelpers::EnsureLevel(this, mDragStart.level + 1);
    if (mIsPool) UserToolBuyBuildHelpers::EnsureLevel(this, -1);
}

// 0x693e49
void cTSUserToolDeckFoundation::FinishDrag()
{
    mOutline.clear();
    if (mMayPlace) {
        PushUndoable(mDeckRecord.Get());
    } else {
        mDeckRecord->Shutdown();
    }
    undorecords::Renew(mDeckRecord, mUndoManager);
    mIsDragging = false;
    UpdateMode();
}

// 0x696e62
bool cTSUserToolDeckFoundation::UpdateArea(const LayerVertex *cursor)
{
    // Both corners are on the level of the start.
    LayerVertex first = mDragStart;
    LayerVertex second = *cursor;
    second.level = mDragStart.level;
    if (IsRectangle()) {
        if (second.x < first.x) std::swap(first.x, second.x);
        if (second.y < first.y) std::swap(first.y, second.y);
    } else {
        const float dx = second.x - first.x;
        const float dy = second.y - first.y;
        if ((std::fabs(dy) > std::fabs(dx) ? dy : dx) <= 0.0f) std::swap(first, second);
    }

    ClearMarks();
    mIsMarked = true;
    mFrom = TileOf(first);
    mTo = TileOf(second);
    if (mIsPool) mFrom.level = mTo.level = std::max(cursor->level, 0);
    mOutline.clear();
    wallplacement::OutlineArea(mKind, mVariant != 0, &mFrom, &mTo, &mOutline);

    RemoveAllTooltips();
    SnapState report;
    const bool isAllowed = IsBuilding() ? CanBuild(&report) : CanRemove(&report);
    if (isAllowed) {
        UpdateCost();
    } else {
        mOutline.clear();
        UserToolBuyBuildHelpers::ShowSnapErrors(this, &report, 1);
        if (mFrom.x == mTo.x && mFrom.y == mTo.y && mFrom.level == mTo.level) ShowCost(this, 0);
    }
    ShowDimensions(this, static_cast<int32_t>(first.x), static_cast<int32_t>(first.y), static_cast<int32_t>(second.x),
                   static_cast<int32_t>(second.y), IsDiagonal());
    const bool mayPlace = isAllowed && mCanAfford;
    MarkArea(mayPlace);
    ShowPreviewShape(first, second, isAllowed);
    return mayPlace;
}

// 0x693ce3
void cTSUserToolDeckFoundation::Build()
{
    deckfoundation::BuildDeck(mProduct, &mFrom, &mTo, mElevation, mDeckRecord.Get());
    if (mIsStage) {
        RebuildFloor(mFrom.level);
        return;
    }
    // The toolbar goes up to where the deck can be seen.
    const bool isSeenFromBelow = mIsPool || (!IsUpward() && mFrom.level != 0);
    const int32_t level = isSeenFromBelow ? mFrom.level : mFrom.level + 1;
    if (Toolbar()->Level() < level) Toolbar()->SetLevel(level);
}

// 0x697409
void cTSUserToolDeckFoundation::Remove()
{
    SnapState report;
    deckfoundation::RemoveDeck(mProduct, &mFrom, &mTo, mElevation, mDeckRecord.Get(), &report);
    if (mIsStage) RebuildFloor(mFrom.level);
}

// 0x696bb8
void cTSUserToolDeckFoundation::UpdateCost()
{
    nTSWorld::cIWorldDB *const world = worldsvc::GetWorldDB();
    const uint32_t newDeck = IsBuilding() ? mDeckId : deckfoundation::kNoDeck;
    const int32_t price = cTSUserToolUndoableDeckFoundation::PriceOf(&newDeck, false);
    float total = 0.0f;
    const auto addQuarter = [&](const WorldTile &quarter) {
        const uint32_t oldDeck = world->GetDeckFoundation(&quarter);
        if (oldDeck == newDeck) return;
        total += static_cast<float>(price - cTSUserToolUndoableDeckFoundation::PriceOf(&oldDeck, true)) * 0.25f;
    };
    if (!IsUndoCostSuppressed()) {
        const int32_t levels = mIsPool ? -1 : 0;
        const TileCoord from = deckfoundation::OnLevel(mFrom, levels);
        const TileCoord to = deckfoundation::OnLevel(mTo, levels);
        if (IsRectangle()) {
            deckfoundation::ForEachQuarterInBox(from, to, addQuarter);
        } else {
            deckfoundation::ForEachQuarterInDiamond(from, to, addQuarter);
        }
    }
    const auto cost = static_cast<int32_t>(std::floor(total));
    ShowCost(this, cost);
    mCanAfford = UserToolBuyBuildHelpers::CanAfford(cost);
}

void cTSUserToolDeckFoundation::CommitRecords()
{
    if (mWallRecord) mWallRecord->Commit();
    if (mDeckRecord) mDeckRecord->Commit();
}

void cTSUserToolDeckFoundation::HideFeedback()
{
    RemoveAllTooltips();
    HideCost(this);
    HideDimensions(this);
}

// ==== the preview ====

bool cTSUserToolDeckFoundation::HasNoExtent() const
{
    if (IsRectangle()) return mFrom.x >= mTo.x || mFrom.y >= mTo.y;
    return mFrom.x + mFrom.y == mTo.x + mTo.y || mFrom.x - mFrom.y == mTo.x - mTo.y;
}

template <class Visit> void cTSUserToolDeckFoundation::ForEachMarkedPart(Visit visit) const
{
    const int32_t levels = IsBuilding() ? 0 : LevelsToFloor();
    const TileCoord from = deckfoundation::OnLevel(mFrom, levels);
    const TileCoord to = deckfoundation::OnLevel(mTo, levels);
    if (from.level < mWorldDB->GetMinLevel() || from.level > mWorldDB->GetMaxLevel() || HasNoExtent()) return;
    ForEachPart(from, to, visit);
}

// 0x69747d
void cTSUserToolDeckFoundation::ClearMarks()
{
    if (!mIsMarked) return;
    ForEachMarkedPart([this, floors = FloorManager()](const TileQuadrant &part) {
        if (IsDiagonal() && !IsInWorld(part)) return;
        const WorldTile tile = deckfoundation::QuarterOf(part);
        floors->RefreshTile(&tile, nullptr);
    });
}

// 0x697ae2
void cTSUserToolDeckFoundation::MarkArea(bool isFine)
{
    nTSSG::cIFloorManager *const floors = FloorManager();
    ForEachMarkedPart([&](const TileQuadrant &part) {
        if (IsDiagonal() && !IsInWorld(part)) return;
        MarkTile(&part, isFine ? kFineFloor : kFaultyFloor, floors->GetFloor(part.level));
    });
}

// 0x697a51
void cTSUserToolDeckFoundation::MarkTile(const TileQuadrant *tile, const char *material, nTSSG::cIFloor *floor)
{
    const WorldTile place = deckfoundation::QuarterOf(*tile);
    nTSWorld::WorldPoint centre;
    worldmath::QuadrantCentre(&centre.x, tile);
    const auto isThere = [&] {
        if (mIsPool) return !worldstructure::IsPositionSupported(&centre, true, false, false);
        return mWorldDB->HasFloor(&place, place.segments, true);
    };
    if (!IsBuilding() && !isThere()) return;
    floor->SetFloor(material, &place, static_cast<uint16_t>(mWorldDB->GetFloorRotation(&place)), true);
}

void cTSUserToolDeckFoundation::ClearPreviewShape()
{
    nGZSceneGraph::cShapeLodInfo info;
    const auto *const filled = static_cast<const nGZSceneGraph::cShapeLodInfo *>(mPreviewShape->GetRenderInfo(&info));
    if (filled->mPartCount == 1) mPreviewShape->RemovePart(0);
}

// The box goes from the ground under the area up to the top of the deck.
void cTSUserToolDeckFoundation::ShowPreviewShape(const LayerVertex &first, const LayerVertex &second, bool isFine)
{
    nTSWorld::cIWorldDB *const world = worldsvc::GetWorldDB();
    const TileCoord startTile = TileOf(mDragStart);
    const WorldTile start{startTile.x, startTile.y, mFrom.level};
    Vec3 low = OnGround(first);
    low.z = mFrom.level == 0 ? world->GetLevelBottom() : world->GetElevation(&start);
    Vec3 high = OnGround(second);
    high.z = (mIsStage ? kStageHeight : 0.0f) + mElevation + kBoxClearance;

    cRZAutoRefCount<cIGeometryNode> box;
    if (IsRectangle()) {
        nGZSceneGraph::MakeBoxMesh(box.AsOut(), &low.x, &high.x);
    } else {
        MakeDiamondMesh(box.AsOut(), &low, &high);
    }
    ClearPreviewShape();
    mPreviewShape->AddPart(box.Get(), 0);
    nGZSceneGraph::BindNamedBuilderItems(isFine ? kFineBox : kFaultyBox, box.Get(), mPreviewShape.Get());
}

// 0x697ecc
void __cdecl RebuildFloor(int32_t level)
{
    nTSSG::cIFloorManager *const floors = FloorManager();
    if (!floors) return;
    if (nTSSG::cIFloor *const floor = floors->GetFloor(level)) floor->SetThickness(true, true);
}

// 0x6936d8
cIGeometryNode **__cdecl MakeDiamondMesh(cIGeometryNode **out, const Vec3 *low, const Vec3 *high)
{
    *out = nullptr;
    GZCOM()->GetClassObject(kGeometryNodeClass, cIGeometryNode::kIid, out);
    cIIndexedMeshBuilder *mesh = nullptr;
    GZCOM()->GetClassObject(kIndexedMeshBuilderClass, cIIndexedMeshBuilder::kIid, &mesh);
    // ORIGINAL-BUG: 0x693782 and 0x693786 check neither the node nor the mesh.
    (*out)->AddPart(mesh);

    struct Corner {
        float x, y;
    };
    Corner corners[] = {{low->x, low->y}, {}, {}, {high->x, high->y}};
    worlditer::RotateCornersFloat(low->x, low->y, high->x, high->y, &corners[1].x, &corners[1].y, &corners[2].x,
                                  &corners[2].y);
    if (high->y - low->y > high->x - low->x) {
        std::swap(corners[0], corners[1]);
        std::swap(corners[2], corners[3]);
    }

    mesh->Reset(false);
    for (const float z : {low->z, high->z}) {
        for (const Corner &corner : corners) {
            const float position[] = {corner.x, corner.y, z};
            mesh->AddPosition(position);
        }
    }
    // ORIGINAL-BUG: 0x6938a5: the sides' normals are not of unit length: sqrt(2) was meant to divide.
    const float side = std::sqrt(2.0f);
    const float normals[][3] = {{side, -side, 0.0f},  {-side, side, 0.0f}, {side, side, 0.0f},
                                {-side, -side, 0.0f}, {0.0f, 0.0f, 1.0f},  {0.0f, 0.0f, -1.0f}};
    for (const float *const normal : normals) mesh->AddNormal(normal);

    mesh->SetGroupName("subset0");
    // The corners of the four sides, the top and the bottom, each with the normal of the same number.
    static constexpr uint32_t kFaces[][4] = {{1, 3, 7, 5}, {2, 0, 4, 6}, {3, 2, 6, 7},
                                             {0, 1, 5, 4}, {4, 5, 7, 6}, {2, 3, 1, 0}};
    uint32_t number = 0;
    for (const auto &face : kFaces) {
        mesh->MarkUnknown();
        mesh->AddNormalIndex(number++);
        mesh->AddPositionIndices(4, face, 0);
        mesh->CommitGroup();
    }
    mesh->Finish();
    mesh->Release();
    return out;
}
