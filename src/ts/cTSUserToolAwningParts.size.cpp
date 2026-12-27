// What the awning, garden plot and modular stairs tools share (src/ts/cTSUserToolAwningParts.h). Built for size, as the
// original is.
#include "ts/cTSUserToolAwningParts.h"

#include "compgeom/CompGeom.h"
#include "gz/cIGZCOM.h"
#include "gz/cHitTrackPlayerServices.h" // GetCachedSoundSystem
#include "rz/StaticGetters.h" // GZCOM
#include "sg/SGUtilities.h"
#include "sg/SgSystemService.h"
#include "sg/cGeometryNode.h"
#include "sg/cSceneManager.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ui/cTSWinSceneGraph.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"

#include <algorithm>

using nGZCompGeom::NearlyEqual;
using nGZCompGeom::Vec3;
using nGZSceneGraph::cIGeometryNode;
using nGZSceneGraph::cIShape;
using nGZSceneGraph::cIShapeRefNode;
using nGZSceneGraph::cShapeLodInfo;
using nTSWorld::cIWorldDB;
using nTSWorld::WorldTile;

namespace toolparts {
namespace {

constexpr uint32_t kShapeClass = 0xfc6eb1f7;
constexpr uint32_t kShapeRefNodeClass = 0x65245517;
constexpr uint32_t kPlaySoundEvent = 1;
constexpr const char *kPoofEffect = "build_mode_tool_poof";
constexpr const char *kAllowedMaterial = "DeckFoundationPreviewPlaceable";
constexpr const char *kRefusedMaterial = "DeckFoundationPreviewNotPlaceable";

WorldCell CellOf(const GroundCursorPos &position)
{
    WorldCell tile;
    worldmath::PositionToTile(&tile.x, &position.x);
    return tile;
}

nTSSG::cISceneManager *SceneManager() { return static_cast<nTSSG::cISceneManager *>(nTSSG::GetCachedSceneManager()); }

} // namespace

uint32_t ChosenId(uint32_t choice) { return *reinterpret_cast<cIToolChoice *>(choice)->GetChosenId(); }

// ---- the window's displays ----

void HideDisplays(cTSUserToolBuyBuild *tool)
{
    tool->RemoveAllTooltips();
    toolindicators::HideCost(tool);
    toolindicators::HideDimensions(tool);
}

// ---- sounds and effects ----

void PlayToolSound(uint32_t key)
{
    if (cIGZSndSys *const sound = GetCachedSoundSystem()) sound->PostEvent(kPlaySoundEvent, key, 0, 0, 0);
}

void SpawnPoof(cTSUserToolBase *tool, const GroundCursorPos &position)
{
    fx::Vector3 onGround;
    worldmath::WithGroundHeight(&onGround.x, &position.x);
    tool->SpawnOneShotEffect(kPoofEffect, &onGround);
}

// ---- the cursor's positions ----

GroundCursorPos RoundedPosition(const GroundCursorPos *position)
{
    GroundCursorPos rounded;
    worldmath::RoundPositionDown(&rounded.x, &position->x);
    return rounded;
}

bool IsSamePlace(const GroundCursorPos &a, const GroundCursorPos &b)
{
    return a.level == b.level && NearlyEqual(a.x, b.x) && NearlyEqual(a.y, b.y);
}

// ---- the area ----

AreaCorners CornersOf(const GroundCursorPos &start, const GroundCursorPos &end)
{
    return {{std::min(start.x, end.x), std::min(start.y, end.y), start.level},
            {std::max(start.x, end.x), std::max(start.y, end.y), start.level}};
}

void AreaTiles::SetFrom(const AreaCorners &corners)
{
    mFirst = CellOf(corners.low);
    mEnd = CellOf(corners.high);
}

WorldCell AreaTiles::Last() const
{
    const WorldCell last{mEnd.x - 1, mEnd.y - 1, mEnd.level};
    return last.x < mFirst.x || last.y < mFirst.y ? mFirst : last;
}

bool AreaTiles::IsSingleCorner() const
{
    return mFirst.x == mEnd.x && mFirst.y == mEnd.y && mFirst.level == mEnd.level;
}

void AreaBox::AddToScene()
{
    if (mNode) return;
    GZCOM()->GetClassObject(kShapeClass, cIShape::kIid, mShape.AsPPVoid());
    GZCOM()->GetClassObject(kShapeRefNodeClass, cIShapeRefNode::kIid, mNode.AsPPVoid());
    mNode->AddShape(mShape.Get());
    SceneManager()->AddNode(mNode.Get());
}

void AreaBox::RemoveFromScene()
{
    if (!mNode) return;
    Clear();
    SceneManager()->RemoveNode(mNode.Get());
    mNode->RemoveShape(mShape.Get());
    mNode = nullptr;
    mShape = nullptr;
}

void AreaBox::Clear()
{
    cShapeLodInfo info;
    if (static_cast<const cShapeLodInfo *>(mShape->GetRenderInfo(&info))->mPartCount == 1) mShape->RemovePart(0);
}

void AreaBox::Show(const AreaCorners &corners, const GroundCursorPos &start, bool allowed, float groundTop,
                   float thickness)
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    const bool onGround = start.level == 0;
    float bottom;
    if (onGround) {
        bottom = world->GetLevelBottom();
    } else {
        const WorldTile tile = TileOf(CellOf(start));
        bottom = world->GetElevation(&tile);
    }

    Vec3 low, high;
    worldmath::WithGroundHeight(&low.x, &corners.low.x);
    worldmath::WithGroundHeight(&high.x, &corners.high.x);
    low.z = bottom;
    high.z = onGround ? groundTop : bottom + thickness;

    cRZAutoRefCount<cIGeometryNode> box;
    nGZSceneGraph::MakeBoxMesh(box.AsOut(), &low.x, &high.x);
    Clear();
    mShape->AddPart(box.Get(), 0);
    nGZSceneGraph::BindNamedBuilderItems(allowed ? kAllowedMaterial : kRefusedMaterial, box.Get(), mShape.Get());
}

} // namespace toolparts
