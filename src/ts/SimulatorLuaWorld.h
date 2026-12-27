#pragma once
#include "gz/cGZLua5Api.h"

// The library nWorld of the simulator's scripts: the lot, its tiles, levels, rooms and walls, and where objects stand. A script calls
// these by their names (`nWorld.HasRoof(x, y)`). Each takes its arguments from the stack, in the order given here, and answers the
// number of its results, one unless it says otherwise.
//
// A point is x, y and the level, counted from 0; a tile is the point's whole numbers. A wall is the place of a section in the graph of
// all walls, and its side 0 or 1. An object is named by its id: one that is not there ends the script with an error. RVAs are 1.18.0.187.
namespace nTSSimulatorLua::nWorld {

// The bounds of the lot, in tiles.
int __cdecl GetMinX(lua_State *state);      // 0x5646a0
int __cdecl GetMaxX(lua_State *state);      // 0x564310
int __cdecl GetMinY(lua_State *state);      // 0x564720
int __cdecl GetMaxY(lua_State *state);      // 0x564390
int __cdecl GetLotSizeX(lua_State *state);  // 0x563d40
int __cdecl GetLotSizeY(lua_State *state);  // 0x563dc0
int __cdecl GetMinTileX(lua_State *state);  // 0x5645a0
int __cdecl GetMinTileY(lua_State *state);  // 0x564620
int __cdecl GetMaxTileX(lua_State *state);  // 0x564210
int __cdecl GetMaxTileY(lua_State *state);  // 0x564290
int __cdecl GetNumTilesX(lua_State *state); // 0x565870
int __cdecl GetNumTilesY(lua_State *state); // 0x5658f0
int __cdecl GetMinLevel(lua_State *state);  // 0x564520
int __cdecl GetMaxLevel(lua_State *state);  // 0x564190
int __cdecl GetNumLevels(lua_State *state); // 0x565590

// What is at a point.
int __cdecl IsOnLot(lua_State *state);             // 0x56b8c0: point
int __cdecl HasSolidFloor(lua_State *state);       // 0x569f90: point
int __cdecl HasSolidGround(lua_State *state);      // 0x56a0b0: point
int __cdecl HasRoof(lua_State *state);             // 0x569e90: x, y; a roof on any level
int __cdecl IsOutsideForWeather(lua_State *state); // 0x56b990: point
int __cdecl IsLocked(lua_State *state);            // 0x56b690: point; its tile may not be built on
int __cdecl HasDriveway(lua_State *state);         // 0x569e10: point
int __cdecl HasStage(lua_State *state);            // 0x56a1d0: point; a stage on the quarter of the tile the point is in
int __cdecl HasStageAny(lua_State *state);         // 0x56a260: point; a stage on any quarter of its tile
int __cdecl IsLoadBearing(lua_State *state);       // 0x56b5a0: point; it is in a room that load-bearing walls make
int __cdecl GetRoomAtLocation(lua_State *state);            // 0x5673c0: tile x, y, level
int __cdecl GetLoadBearingRoomAtLocation(lua_State *state); // 0x563650: tile x, y, level

// What is on the ground at x, y.
int __cdecl IsPoolOnTile(lua_State *state);                   // 0x56ba70: x, y
int __cdecl IsWaterOnTile(lua_State *state);                  // 0x56be30: x, y; under one corner of the tile at least
int __cdecl IsWaterOnEntireTile(lua_State *state);            // 0x56bdb0: x, y; under all its corners
int __cdecl IsDeckOnTile(lua_State *state);                   // 0x56b3a0: x, y; on any level
int __cdecl IsBeachLocation(lua_State *state);                // 0x563200: x, y, the zones asked about (IsPointInLotRoadZone)
int __cdecl GetSnowAccumulationLevelOnTile(lua_State *state); // 0x567c90: x, y
int __cdecl GetTerrainElevationForXY(lua_State *state);       // 0x568bf0: x, y
int __cdecl GetWaterElevationForXY(lua_State *state);         // 0x569aa0: x, y

// Where objects stand.
int __cdecl GetObjectTile(lua_State *state);                // 0x566230: object; three results: x, y, level
int __cdecl GetObjectTiles(lua_State *state);               // 0x5662f0: object; {{x, y, level}, ...}, one for each tile it covers
int __cdecl GetObjectLocation(lua_State *state);            // 0x566030: object; three results: x, y, level
int __cdecl GetObjectsOnTile(lua_State *state);             // 0x5666e0: tile x, y, level[, all]; {object id, ...}
int __cdecl GetTerrainElevationForObject(lua_State *state); // 0x568af0: object
int __cdecl GetWaterElevationForObject(lua_State *state);   // 0x5699a0: object
// Moves an object when it may stand there; whether it did. `facing` is an eighth of a turn, 0 to 7.
int __cdecl MoveObjectToLocation(lua_State *state);     // 0x56c480: object, point[, facing]; keeps its facing without one
int __cdecl CanMoveObjectToLocation(lua_State *state);  // 0x55f270: object, point[, facing]; only asks
int __cdecl MoveObjectToWallLocation(lua_State *state); // 0x56c5f0: object, wall, side, an unused value, facing
int __cdecl FindLocationForObject(lua_State *state);    // 0x560c60: object, target; to a free place near the target, in its room

// Walls.
int __cdecl IsWallBetweenPoints(lua_State *state);            // 0x569840: point, point
int __cdecl IsLoadWallBetweenPoints(lua_State *state);        // 0x563740: point, point
int __cdecl GetNumWallSections(lua_State *state);             // 0x565970
int __cdecl GetRoomOnSideOfWall(lua_State *state);            // 0x5674b0: wall, side
int __cdecl GetTileOnSideOfWall(lua_State *state);            // 0x568cb0: wall, side; {x, y, level}, all -1 without such a wall
int __cdecl GetOrientationAwayFromWallSide(lua_State *state); // 0x5668d0: wall, side; {facing, whether the wall is diagonal}

// Has the picture of the lot in the neighbourhood made again; whether there is a lot to do it.
int __cdecl SetLotImposterDirty(lua_State *state); // 0x570b20

} // namespace nTSSimulatorLua::nWorld
