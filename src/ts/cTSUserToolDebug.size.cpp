// The developers' tool that describes the lot (src/ts/cTSUserToolDebug.h). Built for size, as the original is.
#include "ts/cTSUserToolDebug.h"

#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "sg/SgSystemService.h"
#include "sg/cITSSGSystem.h"
#include "sg/cTerrain.h"
#include "simantics/SimGeometry.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSProductBuildStructures.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSUserToolEyedropper.h" // TargetKind: PickElement's answers
#include "ui/cTSMainToolbar.h"
#include "world/WorldHeights.h"
#include "world/WorldIterators.h"
#include "world/WorldLotQueries.h"
#include "world/WorldService.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"
#include "world/cPartitionManager.h"
#include "world/cWorldDB.h"
#include "world/cWorldOutsideSupport.h"

#include <cfloat>

using Target = cTSUserToolEyedropper;
using nTSWorld::WorldTile;
using worldstructure::WallSegment;

namespace {

constexpr int8_t kWholeTile = 0xf;
constexpr uint32_t kNoAwning = 0xffffffff;
constexpr int32_t kPlainTooltip = 0;

const char *YesOrNo(bool value) { return value ? "yes" : "no"; }

const char *NameOrNone(const nTSWorld::WorldName &name) { return name.text && *name.text ? name.text : "none"; }

const char *QuadrantName(int32_t quadrant)
{
    switch (quadrant) {
    case 1: return "west";
    case 2: return "north";
    case 4: return "east";
    case 8: return "south";
    }
    return "";
}

const char *AwningDirection(int32_t eighths)
{
    switch (eighths) {
    case 2: return "West";
    case 4: return "South";
    case 6: return "East";
    }
    return "North";
}

// 0x7f2b80 (__cdecl on two pointers)
const char *AwningModelName(uint32_t product, AwningPiece piece)
{
    return static_cast<cITSProductAwning *>(TSGlobals()->GetCatalog()->FindAwningByKey(product))->GetModelName(piece);
}

// The awning over the tile: its model and where it faces.
cRZString DescribeAwning(nTSWorld::cIWorldDB *world, const WorldTile &tile)
{
    cRZString text;
    if (world->GetAwning(&tile) == kNoAwning) {
        text.FromChar("no");
        return text;
    }
    const nTSWorld::WorldPair awning = world->GetAwningPair(&tile);
    int32_t piece = -1;
    int32_t direction;
    worldlot::AwningKindAndTurns(awning.second, &piece, &direction);
    text.Sprintf("%s %s", AwningModelName(awning.first, static_cast<AwningPiece>(piece)), AwningDirection(direction));
    return text;
}

} // namespace

// 0x6845f4
cTSUserToolDebug::cTSUserToolDebug() { SetButtonMask(1); }

// 0x68462c
cTSUserToolDebug::~cTSUserToolDebug() noexcept = default;

// 0x68465b
cIGZUnknown *__cdecl cTSUserToolDebug::Create() { return new cTSUserToolDebug; }

// 0x68468d
uint32_t cTSUserToolDebug::UnidentifiedSlot15() { return kClassId; }

// 0x684656
void cTSUserToolDebug::OnDeactivateTool() { RemoveAllTooltips(); }

// 0x684693
void cTSUserToolDebug::OnEventMove(const int32_t *pos)
{
    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (toolbar && toolbar->PanelMode() == cITSMainToolbar::kNeighborhoodMode) return;

    GroundCursorPos position{-1.0f, -1.0f, 0};
    WallSegment wall;
    worlditer::TileCoord awningTile{-1, -1, 0};
    nTSSG::cIObject *object;
    uint32_t wallId = 0;
    float distance = FLT_MAX;
    switch (PickElement(pos[0], pos[1], &position.x, &wall, &awningTile, &object, &wallId, &distance)) {
    case Target::kNothing: {
        GroundCursorPos ground{-1.0f, -1.0f, 0};
        if (PickFloorOrTerrain(pos[0], pos[1], &ground.x, false)) DescribeTileAt(ground);
        break;
    }
    case Target::kFloor:
    case Target::kCeiling: DescribeTileAt(position); break;
    case Target::kWallPattern: DescribeWall(wall); break;
    case Target::kAwning:
        simgeom::TileCentre(&position.x, &awningTile.x);
        DescribeTileAt(position);
        break;
    }
}

// 0x684c40
void cTSUserToolDebug::DescribeWall(const WallSegment &wall)
{
    RemoveAllTooltips();
    nTSWorld::cIPartitionManager *const walls = worldsvc::GetWorldDB()->GetPartitions();
    cRZString text;
    text.Sprintf("Level: %d\nWall Locator: (%.0f, %.0f)->(%.0f, %.0f)\nWall Style: %d\nWall Pattern: %s\n",
                 wall.from.level, wall.from.x, wall.from.y, wall.to.x, wall.to.y, walls->GetWallId(&wall),
                 NameOrNone(walls->GetWallRecord(&wall)));
    ShowTooltipAtLastMouse(&text, kPlainTooltip);
}

// 0x6847a6
void cTSUserToolDebug::DescribeTileAt(const GroundCursorPos &position)
{
    RemoveAllTooltips();
    nTSWorld::cIWorldDB *const world = worldsvc::GetWorldDB();
    nTSWorld::cIPartitionManager *const rooms = world->GetPartitions();

    worldmath::TileQuadrant at;
    worldmath::PositionToTileQuadrant(&at, &position.x);
    const WorldTile quadrant{at.x, at.y, at.level, at.quadrant};
    const WorldTile tile{at.x, at.y, at.level, kWholeTile};
    WorldTile corner{};
    worldmath::RoundPositionToTile(&corner.x, &position.x);

    cRZString text;
    text.Sprintf("Level: %d\nRoom (Light,Load,Place): (%d,%d,%d)\n", tile.level,
                 rooms->GetRoomAtPosition(&position.x, 0, true), rooms->GetRoomAtPosition(&position.x, 1, true),
                 rooms->GetRoomAtPosition(&position.x, 2, true));

    auto *const system = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService());
    auto *const terrain = static_cast<nTSSG::cITerrain *>(system->GetTerrain());
    cRZString part;
    part.Sprintf("Vertex: (%d, %d)\n- Ground Height: %.4f\n- Water Height: (%.4f, %.4f)\n", corner.x, corner.y,
                 world->GetElevation(&corner), world->GetTerrain()->GetHeight(corner.x, corner.y),
                 terrain->GetWaterHeight(corner.x, corner.y));
    text.Append(part);

    part.Sprintf("Tile: (%d, %d)\n- Num Objects on Ground: %d\n- Has Water: %s\n- Has Pool: %s\n- Flat: %s\n- Locked: %s\n"
                 "- Awning: %s\n",
                 tile.x, tile.y, world->CountObjects(&tile), YesOrNo(world->IsAboveGround(&corner)),
                 YesOrNo(worldheights::IsLevelBelowDeckFoundation(&at)), YesOrNo(worldstructure::IsTileFlat(&tile)),
                 YesOrNo(world->GetByteTile(&tile)), DescribeAwning(world, tile).ToChar());
    text.Append(part);

    const nTSWorld::WorldPoint point{position.x, position.y, position.level};
    part.Sprintf("Tile Quadrant: %s\n- Floor Pattern: %s\n- Surface Type: %d\n- Visible: %s\n- Floorable: %s\n"
                 "- Outside for Weather: %s\n",
                 QuadrantName(at.quadrant), NameOrNone(world->GetFloorPatternName(&quadrant)),
                 world->GetDeckFoundation(&quadrant), YesOrNo(world->GetFloorVisibility(&quadrant, nullptr)),
                 YesOrNo(worldstructure::StructureNear(&quadrant, nullptr)),
                 YesOrNo(world->GetOutsideSupport()->IsOutsideAt(&point)));
    text.Append(part);

    float onGround[3];
    worldmath::WithGroundHeight(onGround, &position.x);
    ShowTooltipAt(&text, onGround, 0, kPlainTooltip, nullptr, 0);
}
