#include "ts/SimulatorLuaWorld.h"

#include "game/vtable.h" // As: views what the object table gives as the hand-written interface
#include "gz/cGZLua5Internals.h" // ThreadOf
#include "gz/cGZMessageServer2.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/ObjectTrackerHost.h"
#include "rz/RZMessageServer.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "simantics/SimGeometry.h"
#include "ts/ObjectParts.h"
#include "ts/SimulatorLuaHelpers.h"
#include "ts/cTSObject.h"
#include "world/ObjectPlacement.h"
#include "world/ObjectPlacementChecks.h"
#include "world/WorldHeights.h"
#include "world/WorldLotQueries.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldService.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"
#include "world/WorldTileRects.h"
#include "world/cPartitionManager.h"
#include "world/cWallEdge.h"
#include "world/cWallGraph.h"
#include "world/cWallSection.h"
#include "world/cWallVertex.h"
#include "world/cWorldDB.h"
#include "world/cWorldOutsideSupport.h"
#include "world/cWorldRoof.h"

#include <bit>
#include <cstdint>
#include <optional>

using nGZLua5::ThreadOf;
using nTSWorld::WorldCell;
using nTSWorld::WorldPoint;
using nTSWorld::WorldTile;
using worldmath::TileQuadrant;
using worldstructure::WallSegment;

namespace nTSSimulatorLua::nWorld {

namespace {

const char kNoSuchObject[] = "Could not find object: %d";
const char kNoObjectTiles[] = "Could not find object tile references: %d";

// Whose walls and rooms a script asks about (cIPartitionManager::GraphForKind, GetRoomAtPosition).
constexpr int32_t kAllWalls = 0;
constexpr int32_t kLoadBearingWalls = 4;
constexpr int32_t kLoadBearingRooms = 1;
constexpr int32_t kRooms = 2;

constexpr uint32_t kLotEditedMessage = 0xdd;

// The attributes of an object asked for here, and the flags that keep it out of GetObjectsOnTile.
constexpr uint32_t kAttributeFacingStep = 0x17; // in eighths of a turn
constexpr uint32_t kAttributeState = 0x38;
constexpr uint16_t kUnidentifiedStateBits = 0x5;
constexpr uint32_t kFlagToBeDeleted = 0x10000;
constexpr uint32_t kFlagBeingDeleted = 0x20000;

nTSWorld::cIWorldDB *World() { return worldsvc::CachedWorldDB(); }

int AnswerNumber(lua_State *state, double number)
{
    ThreadOf(state)->PushNumber(number);
    return 1;
}

int AnswerBoolean(lua_State *state, bool value)
{
    ThreadOf(state)->PushBoolean(value);
    return 1;
}

// ---- the arguments ----

float ToFloat(cIGZLua5Thread *thread, int32_t argument) { return static_cast<float>(thread->ToNumber(argument)); }

// x and y at `first`; the level is not asked for.
WorldPoint ToGroundPoint(cIGZLua5Thread *thread, int32_t first, int32_t level = 0)
{
    const float x = ToFloat(thread, first);
    const float y = ToFloat(thread, first + 1);
    return {x, y, level};
}

WorldPoint ToPoint(cIGZLua5Thread *thread, int32_t first)
{
    WorldPoint point = ToGroundPoint(thread, first);
    point.level = static_cast<int32_t>(thread->ToUnsigned(first + 2));
    return point;
}

WorldTile TileOf(const WorldPoint &point) { return {static_cast<int32_t>(point.x), static_cast<int32_t>(point.y), point.level}; }

TileQuadrant QuadrantOf(const WorldPoint &point)
{
    TileQuadrant quadrant;
    worldmath::PositionToTileQuadrant(&quadrant, &point.x);
    return quadrant;
}

bool IsInside(const WorldPoint &point)
{
    const TileQuadrant quadrant = QuadrantOf(point);
    const WorldTile tile{quadrant.x, quadrant.y, quadrant.level};
    return World()->IsInside(&tile);
}

// The object of the id at `argument`. The script ends when there is none.
cITSObject *ToObject(cIGZLua5Thread *thread, int32_t argument)
{
    const uint32_t id = thread->ToUnsigned(argument);
    auto *const object = As<cITSObject>(ObjectTable()->GetObjectById(static_cast<int32_t>(id)));
    LuaAssert(thread, object != nullptr, kNoSuchObject, id);
    return object;
}

// The facing a script names as its fifth argument, if it gives one.
int32_t ToFacing(cIGZLua5Thread *thread, int32_t otherwise)
{
    if (thread->GetTop() != 5 || thread->Type(5) != LUA_TNUMBER) return otherwise;
    return simgeom::FacingToNotchOffset(static_cast<int32_t>(thread->ToUnsigned(5)));
}

// ---- objects ----

WorldCell TileOfObject(cITSObject *placed)
{
    uint8_t bytes[3];
    WorldCell tile;
    simgeom::TileFromBytes(&tile.x, placed->GetTileBytes(bytes));
    return tile;
}

WorldPoint LocationOf(cITSObject *placed)
{
    const int32_t level = placed->GetCategory(); // from 1; the slot's name is wrong
    WorldPoint location;
    simgeom::PositionToFloats(&location.x, placed->GetFixedPosition(), level);
    return location;
}

bool MayStandAt(cITSObject *moved, const WorldPoint &point, int32_t facing)
{
    return ObjectPlacement::Validate(As<ifaces::cTSObject>(moved), &point.x, &facing, 0.0f, 0.0f, 0, nullptr);
}

bool MoveTo(cITSObject *moved, WorldPoint point, int32_t facing)
{
    if (!MayStandAt(moved, point, facing)) return false;
    moved->BeginPlacementChange();
    moved->SetPosition(&point, 0.0f, 1);
    moved->SetFacing(&facing, 1);
    moved->EndPlacementChange();
    return true;
}

// The tiles the object covers. False when the world does not know those of an object that has a set of them.
bool CollectTiles(cITSObject *occupant, int32_t id, nTSWorld::WorldCellList *tiles)
{
    if (occupant->UnidentifiedSlot107()) return World()->GetObjectCells(id, tiles);
    objectparts::PartRef part;
    if (occupant->ForwardsPrimitives() && occupant->QueryInterface(objectparts::kTrackerIid, part.AsPPVoid())) {
        for (part = part->GetLeadHost(); part; part = part->GetNextHost())
            tiles->push_back(TileOfObject(As<cITSObject>(part->GetMainObject())));
    } else {
        tiles->push_back(TileOfObject(occupant));
    }
    return true;
}

// Pushes {{x, y, level}, ...}. Nothing when the tiles are not known.
bool PushObjectTiles(cIGZLua5Thread *thread, cITSObject *object, int32_t id)
{
    nTSWorld::WorldCellList tiles;
    if (!CollectTiles(object, id, &tiles)) return false;
    thread->NewTable();
    const int32_t table = thread->GetTop();
    int32_t key = 1;
    for (const WorldCell &tile : tiles) {
        thread->PushNumber(key++);
        thread->NewTable();
        const int32_t entry = thread->GetTop();
        SetNumber(thread, entry, 1, tile.x);
        SetNumber(thread, entry, 2, tile.y);
        SetNumber(thread, entry, 3, tile.level);
        thread->RawSet(table);
    }
    return true;
}

// ---- walls ----

nTSWorld::cIWallGraph *Walls(int32_t kind) { return World()->GetPartitions()->GraphForKind(kind); }

nTSWorld::LayerVertex PositionOf(nTSWorld::cIWallVertex *vertex)
{
    const float *const position = vertex->Position();
    return {position[0], position[1], std::bit_cast<int32_t>(position[2])};
}

// The wall a script names by its place and a side of it, at `first`, seen from that side: the ends change places for side 1. Nothing
// without such a wall.
std::optional<WallSegment> ToWallSide(cIGZLua5Thread *thread, int32_t first)
{
    const uint32_t wall = thread->ToUnsigned(first);
    const uint32_t side = thread->ToUnsigned(first + 1);
    nTSWorld::cIWallGraph *const walls = Walls(kAllWalls);
    if (static_cast<int32_t>(wall) >= static_cast<int32_t>(walls->SectionCount())) return std::nullopt;
    nTSWorld::cIWallEdge *const edge = walls->SectionAt(wall)->EdgeAtC(0);
    if (!edge) return std::nullopt;
    const nTSWorld::LayerVertex from = PositionOf(edge->Vertex());
    const nTSWorld::LayerVertex to = PositionOf(edge->DestVertex());
    return side == 0 ? WallSegment{from, to} : WallSegment{to, from};
}

// The middle of the quarter tile that lies on the wall's side.
WorldPoint PointBeside(const WallSegment &wall)
{
    TileQuadrant quadrant;
    worldrect::SegmentToQuadrants(&quadrant, &wall.from.x);
    float centre[3];
    worldmath::QuadrantCentre(centre, &quadrant);
    return {centre[0], centre[1], std::bit_cast<int32_t>(centre[2])};
}

bool WallBetweenPoints(lua_State *state, int32_t kind)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    WorldPoint from = ToGroundPoint(thread, 1);
    from.level = static_cast<int32_t>(ToFloat(thread, 3));
    WorldPoint to = ToGroundPoint(thread, 4);
    to.level = static_cast<int32_t>(ToFloat(thread, 6));
    nTSWorld::cIWallGraph *const walls = Walls(kind);
    return walls && walls->AnyWallCrosses(&from.x, &to.x, nullptr, nullptr, nullptr);
}

int32_t RoomAt(lua_State *state, int32_t kind)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const auto x = static_cast<int32_t>(thread->ToUnsigned(1));
    const auto y = static_cast<int32_t>(thread->ToUnsigned(2));
    const auto level = static_cast<int32_t>(thread->ToUnsigned(3));
    const WorldPoint point{static_cast<float>(x), static_cast<float>(y), level};
    return World()->GetPartitions()->GetRoomAtPosition(&point.x, kind, true);
}

} // namespace

int __cdecl GetMinX(lua_State *state) { return AnswerNumber(state, World()->GetMinXF()); }
int __cdecl GetMaxX(lua_State *state) { return AnswerNumber(state, World()->GetMaxXF()); }
int __cdecl GetMinY(lua_State *state) { return AnswerNumber(state, World()->GetMinYF()); }
int __cdecl GetMaxY(lua_State *state) { return AnswerNumber(state, World()->GetMaxYF()); }
int __cdecl GetLotSizeX(lua_State *state) { return AnswerNumber(state, World()->GetWidthF()); }
int __cdecl GetLotSizeY(lua_State *state) { return AnswerNumber(state, World()->GetHeightF()); }
int __cdecl GetMinTileX(lua_State *state) { return AnswerNumber(state, World()->GetMinX()); }
int __cdecl GetMinTileY(lua_State *state) { return AnswerNumber(state, World()->GetMinY()); }
int __cdecl GetMaxTileX(lua_State *state) { return AnswerNumber(state, World()->GetMaxX()); }
int __cdecl GetMaxTileY(lua_State *state) { return AnswerNumber(state, World()->GetMaxY()); }
int __cdecl GetNumTilesX(lua_State *state) { return AnswerNumber(state, World()->GetWidth()); }
int __cdecl GetNumTilesY(lua_State *state) { return AnswerNumber(state, World()->GetHeight()); }
int __cdecl GetMinLevel(lua_State *state) { return AnswerNumber(state, World()->GetMinLevel()); }
int __cdecl GetMaxLevel(lua_State *state) { return AnswerNumber(state, World()->GetMaxLevel()); }
int __cdecl GetNumLevels(lua_State *state) { return AnswerNumber(state, World()->GetLevelCount()); }

int __cdecl IsOnLot(lua_State *state)
{
    const WorldPoint point = ToPoint(ThreadOf(state), 1);
    return AnswerBoolean(state, World()->IsInWorldPoint(&point));
}

int __cdecl HasSolidFloor(lua_State *state)
{
    const WorldPoint point = ToPoint(ThreadOf(state), 1);
    return AnswerBoolean(state, IsInside(point) && worldheights::HasFloorOrStructureAt(&point, false, false, false));
}

int __cdecl HasSolidGround(lua_State *state)
{
    const WorldPoint point = ToPoint(ThreadOf(state), 1);
    return AnswerBoolean(state, IsInside(point) && worldstructure::IsPositionSupported(&point, false, false, false));
}

int __cdecl HasRoof(lua_State *state)
{
    WorldPoint point = ToGroundPoint(ThreadOf(state), 1);
    bool found = false;
    if (auto *const roofs = static_cast<nTSWorld::cIWorldRoof *>(World()->GetRoofs())) {
        for (point.level = World()->GetLevelCount() - 1; point.level >= 0 && !found; --point.level)
            found = roofs->HasRoofAt(&point, true);
    }
    return AnswerBoolean(state, found);
}

int __cdecl IsOutsideForWeather(lua_State *state)
{
    const WorldPoint point = ToPoint(ThreadOf(state), 1);
    nTSWorld::cIWorldDB *const world = World();
    nTSWorld::cIWorldOutsideSupport *const support = world ? world->GetOutsideSupport() : nullptr;
    return AnswerBoolean(state, support && support->IsOutsideAt(&point));
}

int __cdecl IsLocked(lua_State *state)
{
    const WorldTile tile = TileOf(ToPoint(ThreadOf(state), 1));
    return AnswerBoolean(state, World()->GetByteTile(&tile));
}

int __cdecl HasDriveway(lua_State *state)
{
    const WorldTile tile = TileOf(ToPoint(ThreadOf(state), 1));
    return AnswerBoolean(state, worldobjects::TileHasKind68Object(&tile));
}

int __cdecl HasStage(lua_State *state)
{
    const TileQuadrant quadrant = QuadrantOf(ToPoint(ThreadOf(state), 1));
    return AnswerBoolean(state, worldheights::IsDeckFoundationKind4Tile(&quadrant));
}

int __cdecl HasStageAny(lua_State *state)
{
    const TileQuadrant quadrant = QuadrantOf(ToPoint(ThreadOf(state), 1));
    return AnswerBoolean(state, worldlot::AnyQuadrantIsDeckFoundationKind4(&quadrant));
}

int __cdecl IsLoadBearing(lua_State *state)
{
    const WorldPoint point = ToPoint(ThreadOf(state), 1);
    return AnswerBoolean(state, World()->GetPartitions()->GetRoomAtPosition(&point.x, kLoadBearingRooms, true) > 0);
}

int __cdecl GetRoomAtLocation(lua_State *state) { return AnswerNumber(state, RoomAt(state, kRooms)); }
int __cdecl GetLoadBearingRoomAtLocation(lua_State *state) { return AnswerNumber(state, RoomAt(state, kLoadBearingRooms)); }

int __cdecl IsPoolOnTile(lua_State *state)
{
    constexpr int32_t kPoolLevel = -1;
    const WorldPoint point = ToGroundPoint(ThreadOf(state), 1, kPoolLevel);
    return AnswerBoolean(state, ObjectPlacement::IsDeckFoundationInsideCurvedPool(&point));
}

int __cdecl IsWaterOnTile(lua_State *state)
{
    const WorldTile tile = TileOf(ToGroundPoint(ThreadOf(state), 1));
    return AnswerBoolean(state, worldheights::AnyCornerAboveGround(&tile));
}

int __cdecl IsWaterOnEntireTile(lua_State *state)
{
    const WorldTile tile = TileOf(ToGroundPoint(ThreadOf(state), 1));
    return AnswerBoolean(state, ObjectPlacement::AllCornersAboveGround(&tile.x));
}

int __cdecl IsDeckOnTile(lua_State *state)
{
    const WorldTile tile = TileOf(ToGroundPoint(ThreadOf(state), 1));
    return AnswerBoolean(state, worldheights::TileHasStructure(&tile));
}

int __cdecl IsBeachLocation(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const WorldPoint point = ToGroundPoint(thread, 1);
    const auto zones = static_cast<uint32_t>(thread->ToNumber(3));
    return AnswerBoolean(state, worldheights::IsPointInLotRoadZone(&point, zones));
}

int __cdecl GetSnowAccumulationLevelOnTile(lua_State *state)
{
    const WorldPoint point = ToGroundPoint(ThreadOf(state), 1);
    nTSWorld::cIWorldDB *const world = World();
    nTSWorld::cIWorldOutsideSupport *const support = world ? world->GetOutsideSupport() : nullptr;
    return AnswerNumber(state, support ? support->SnowAt(&point) : 0);
}

int __cdecl GetTerrainElevationForXY(lua_State *state)
{
    const WorldTile tile = TileOf(ToGroundPoint(ThreadOf(state), 1));
    return AnswerNumber(state, World()->GetGroundElevation(tile.x, tile.y));
}

int __cdecl GetWaterElevationForXY(lua_State *state)
{
    const WorldTile tile = TileOf(ToGroundPoint(ThreadOf(state), 1));
    return AnswerNumber(state, World()->GetTerrainHeight(tile.x, tile.y));
}

int __cdecl GetTerrainElevationForObject(lua_State *state)
{
    const WorldTile tile = TileOf(LocationOf(ToObject(ThreadOf(state), 1)));
    return AnswerNumber(state, World()->GetGroundElevation(tile.x, tile.y));
}

int __cdecl GetWaterElevationForObject(lua_State *state)
{
    const WorldTile tile = TileOf(LocationOf(ToObject(ThreadOf(state), 1)));
    return AnswerNumber(state, World()->GetTerrainHeight(tile.x, tile.y));
}

int __cdecl GetObjectTile(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const WorldCell tile = TileOfObject(ToObject(thread, 1));
    thread->PushNumber(tile.x);
    thread->PushNumber(tile.y);
    thread->PushNumber(tile.level);
    return 3;
}

int __cdecl GetObjectTiles(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    cITSObject *const object = ToObject(thread, 1);
    const auto id = static_cast<int32_t>(thread->ToUnsigned(1));
    LuaAssert(thread, PushObjectTiles(thread, object, id), kNoObjectTiles, id);
    return 1;
}

int __cdecl GetObjectLocation(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const WorldPoint location = LocationOf(ToObject(thread, 1));
    thread->PushNumber(location.x);
    thread->PushNumber(location.y);
    thread->PushNumber(location.level);
    return 3;
}

int __cdecl GetObjectsOnTile(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const auto x = static_cast<int32_t>(thread->ToUnsigned(1));
    const auto y = static_cast<int32_t>(thread->ToUnsigned(2));
    const auto level = static_cast<int32_t>(thread->ToUnsigned(3));
    const WorldTile tile{x, y, level};
    const bool all = thread->GetTop() == 4 && thread->Type(4) == LUA_TBOOLEAN && thread->ToBoolean(4);
    nTSWorld::cIWorldDB *const world = World();
    ifaces::GscObjectTable *const objects = ObjectTable();

    thread->NewTable();
    const int32_t table = thread->GetTop();
    int32_t key = 1;
    const int32_t count = world->CountObjects(&tile);
    for (int32_t i = 0; i < count; ++i) {
        auto *const object = As<cITSObject>(objects->FindObject(world->GetObjectAt(i, &tile, true)));
        if (!object || object->TestFlags(kFlagToBeDeleted) || object->TestFlags(kFlagBeingDeleted)) continue;
        if (!all && (object->GetAttribute(kAttributeState) & kUnidentifiedStateBits)) continue;
        SetNumber(thread, table, key++, static_cast<int16_t>(object->GetObjectId()));
    }
    return 1;
}

int __cdecl MoveObjectToLocation(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const WorldPoint point = ToPoint(thread, 2);
    cITSObject *const object = ToObject(thread, 1);
    const int32_t facing = ToFacing(thread, object->GetFacingNotch());
    return AnswerBoolean(state, MoveTo(object, point, facing));
}

int __cdecl CanMoveObjectToLocation(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const WorldPoint point = ToPoint(thread, 2);
    cITSObject *const object = ToObject(thread, 1);
    return AnswerBoolean(state, MayStandAt(object, point, ToFacing(thread, 0)));
}

// ORIGINAL-BUG: 0x56c678 the facing is the fifth argument, as in the functions above, though the ones before it are only three: a script
// that leaves out the fourth gets facing 0.
int __cdecl MoveObjectToWallLocation(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    cITSObject *const object = ToObject(thread, 1);
    const int32_t facing = ToFacing(thread, 0);
    const std::optional<WallSegment> wall = ToWallSide(thread, 2); // DEVIATION(ub-fix): 0x56c717 the original uses a missing edge
    return AnswerBoolean(state, wall && MoveTo(object, PointBeside(*wall), facing));
}

int __cdecl FindLocationForObject(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    cITSObject *const object = ToObject(thread, 1);
    cITSObject *const target = ToObject(thread, 2);

    TSObjectRouteRequest request{};
    request.mLevel = target->GetCategory(); // from 1; the slot's name is wrong
    const int32_t *const position = target->GetFixedPosition();
    request.mHasOrigin = true;
    request.mX = position[0];
    request.mY = position[1];
    request.mDirection = -1; // in any
    request.mSameRoom = true;
    request.mAvoidOccupied = true;
    request.mAvoidWalls = true;
    request.mClearAttr2aBit8 = true;
    request.mUseMargin = true;
    request.mApproachRotation = -1;
    request.mDestObjectId = target->GetObjectId();
    request.mDestFacingNotch = static_cast<int16_t>(target->GetFacingNotch());
    request.mAllowedDirectionsMask = 0xff;

    WorldPoint point{-1.0f, -1.0f, 0};
    int32_t facing = 0;
    if (!object->PlanRoute(&request, &point, &facing)) return AnswerBoolean(state, false);
    // An object of several tiles cannot stand at an angle, nor one that turns by more than an eighth.
    const bool straightOnly = object->ForwardsPrimitives() || static_cast<int16_t>(object->GetAttribute(kAttributeFacingStep)) > 1;
    if (straightOnly && (facing & 1)) return AnswerBoolean(state, false);
    return AnswerBoolean(state, MoveTo(object, point, facing));
}

int __cdecl IsWallBetweenPoints(lua_State *state) { return AnswerBoolean(state, WallBetweenPoints(state, kAllWalls)); }
int __cdecl IsLoadWallBetweenPoints(lua_State *state) { return AnswerBoolean(state, WallBetweenPoints(state, kLoadBearingWalls)); }

int __cdecl GetNumWallSections(lua_State *state)
{
    return AnswerNumber(state, static_cast<int32_t>(Walls(kAllWalls)->SectionCount()));
}

int __cdecl GetRoomOnSideOfWall(lua_State *state)
{
    const std::optional<WallSegment> wall = ToWallSide(ThreadOf(state), 1);
    // DEVIATION(init): 0x567609 without such a wall the original answers what its stack holds.
    const int16_t room = wall ? static_cast<int16_t>(worldstructure::RoomBehindWall(&wall->from.x, kRooms)) : 0;
    return AnswerNumber(state, room);
}

int __cdecl GetTileOnSideOfWall(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    WorldTile tile{-1, -1, -1};
    if (const std::optional<WallSegment> wall = ToWallSide(thread, 1)) tile = TileOf(PointBeside(*wall));
    thread->NewTable();
    const int32_t table = thread->GetTop();
    SetNumber(thread, table, 1, tile.x);
    SetNumber(thread, table, 2, tile.y);
    SetNumber(thread, table, 3, tile.level);
    return 1;
}

int __cdecl GetOrientationAwayFromWallSide(lua_State *state)
{
    // By the signs of the wall's y and x; a wall without a length has no direction.
    static constexpr int32_t kOrientations[3][3] = {
        {7, 0, 5},
        {2, 0, 6},
        {3, 4, 1},
    };
    const auto sign = [](float value) { return (value > 0.0f) - (value < 0.0f); };

    cIGZLua5Thread *const thread = ThreadOf(state);
    int32_t orientation = 0;
    bool diagonal = false;
    if (const std::optional<WallSegment> wall = ToWallSide(thread, 1)) {
        const int dx = sign(wall->to.x - wall->from.x);
        const int dy = sign(wall->to.y - wall->from.y);
        orientation = kOrientations[dy + 1][dx + 1];
        diagonal = dx != 0 && dy != 0;
    }
    thread->NewTable();
    const int32_t table = thread->GetTop();
    SetNumber(thread, table, 1, orientation);
    thread->PushNumber(2);
    thread->PushBoolean(diagonal);
    thread->RawSet(table);
    return 1;
}

int __cdecl SetLotImposterDirty(lua_State *state)
{
    if (!GetCachedSingletonB()) return AnswerBoolean(state, false);
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(kLotEditedMessage);
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(message.Get(), false);
    return AnswerBoolean(state, true);
}

} // namespace nTSSimulatorLua::nWorld
