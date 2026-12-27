#include "hook/hooks.h"
#include "rz/StaticGetters2.h"
#include "simantics/ActionStringInteraction.h"
#include "ts/SimulatorLuaUI.h"
#include "ts/SimulatorLuaWorld.h"

namespace {

// The first three are what the libraries nUI and nWorld of the simulator's scripts call. The rest are the libraries' functions:
// RegisterSimulatorLibrary (0x56e280) alone reaches them, but by tables in the writable .data section (0x1016680, 0x10166f0), which
// callers.py can't prove dead. Our RegisterSimulatorLibrary hands out our functions, so these hooks normally never run.
const HookSpec kHooks[] = {
    {"GetCachedNotificationService", 0x20dfeb, 27, 0x436acd5a, reinterpret_cast<void *>(&GetCachedNotificationService)},
    {"GetCachedDialogManager", 0x20dfd0, 27, 0x73f666a1, reinterpret_cast<void *>(&GetCachedDialogManager)},
    {"CheckRunning", 0x452680, 11, 0x938bb963, reinterpret_cast<void *>(&CheckRunning)},
    {"nTSSimulatorLua_nUI_ShowTextNotification", 0x572720, 32, 0xb8967c7a, reinterpret_cast<void *>(&nTSSimulatorLua::nUI::ShowTextNotification)},
    {"nTSSimulatorLua_nUI_DebugTNS", 0x560c30, 32, 0x4a41aeb9, reinterpret_cast<void *>(&nTSSimulatorLua::nUI::DebugTNS)},
    {"nTSSimulatorLua_nUI_InvalidateSimThumbnail", 0x56b0e0, 32, 0xc065497b, reinterpret_cast<void *>(&nTSSimulatorLua::nUI::InvalidateSimThumbnail)},
    {"nTSSimulatorLua_nUI_OpenProgressDialog", 0x56cb80, 32, 0x7d573a9c, reinterpret_cast<void *>(&nTSSimulatorLua::nUI::OpenProgressDialog)},
    {"nTSSimulatorLua_nUI_CloseProgressDialog", 0x55f500, 32, 0xefff9d42, reinterpret_cast<void *>(&nTSSimulatorLua::nUI::CloseProgressDialog)},
    {"nTSSimulatorLua_nUI_ShowProgressDialogControl", 0x572600, 32, 0x1b10722b, reinterpret_cast<void *>(&nTSSimulatorLua::nUI::ShowProgressDialogControl)},
    {"nTSSimulatorLua_nUI_UpdateSimChooserUI", 0x5737d0, 32, 0x24714225, reinterpret_cast<void *>(&nTSSimulatorLua::nUI::UpdateSimChooserUI)},
    {"nTSSimulatorLua_nUI_AddActionString", 0x55e9a0, 32, 0x5f360887, reinterpret_cast<void *>(&nTSSimulatorLua::nUI::AddActionString)},
    {"nTSSimulatorLua_nUI_UpdateSkewerAndPortrait", 0x5738a0, 32, 0xfbda0513, reinterpret_cast<void *>(&nTSSimulatorLua::nUI::UpdateSkewerAndPortrait)},
    {"nTSSimulatorLua_nWorld_GetMinX", 0x5646a0, 32, 0x598b710d, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::GetMinX)},
    {"nTSSimulatorLua_nWorld_GetMaxX", 0x564310, 32, 0x17543dc9, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::GetMaxX)},
    {"nTSSimulatorLua_nWorld_GetMinY", 0x564720, 32, 0x3fde7142, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::GetMinY)},
    {"nTSSimulatorLua_nWorld_GetMaxY", 0x564390, 32, 0xbdab3d18, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::GetMaxY)},
    {"nTSSimulatorLua_nWorld_GetLotSizeX", 0x563d40, 32, 0xa073d32e, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::GetLotSizeX)},
    {"nTSSimulatorLua_nWorld_GetLotSizeY", 0x563dc0, 32, 0xc626d361, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::GetLotSizeY)},
    {"nTSSimulatorLua_nWorld_IsOnLot", 0x56b8c0, 32, 0xd431b94b, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::IsOnLot)},
    {"nTSSimulatorLua_nWorld_HasSolidFloor", 0x569f90, 32, 0x47df7978, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::HasSolidFloor)},
    {"nTSSimulatorLua_nWorld_HasSolidGround", 0x56a0b0, 32, 0x47df7978, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::HasSolidGround)},
    {"nTSSimulatorLua_nWorld_HasRoof", 0x569e90, 32, 0x19093b54, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::HasRoof)},
    {"nTSSimulatorLua_nWorld_IsOutsideForWeather", 0x56b990, 32, 0x3750bdb4, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::IsOutsideForWeather)},
    {"nTSSimulatorLua_nWorld_IsLocked", 0x56b690, 32, 0x40b0dc68, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::IsLocked)},
    {"nTSSimulatorLua_nWorld_HasDriveway", 0x569e10, 32, 0x40b0dc68, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::HasDriveway)},
    {"nTSSimulatorLua_nWorld_HasStage", 0x56a1d0, 32, 0xf40373a7, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::HasStage)},
    {"nTSSimulatorLua_nWorld_HasStageAny", 0x56a260, 32, 0xf40373a7, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::HasStageAny)},
    {"nTSSimulatorLua_nWorld_IsLoadBearing", 0x56b5a0, 32, 0x40b0dc68, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::IsLoadBearing)},
    {"nTSSimulatorLua_nWorld_GetMinTileX", 0x5645a0, 32, 0x534e7814, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::GetMinTileX)},
    {"nTSSimulatorLua_nWorld_GetMinTileY", 0x564620, 32, 0x351b785b, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::GetMinTileY)},
    {"nTSSimulatorLua_nWorld_GetMaxTileX", 0x564210, 32, 0xb2cf1e4e, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::GetMaxTileX)},
    {"nTSSimulatorLua_nWorld_GetMaxTileY", 0x564290, 32, 0x71013d86, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::GetMaxTileY)},
    {"nTSSimulatorLua_nWorld_GetNumTilesX", 0x565870, 32, 0xb052e5df, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::GetNumTilesX)},
    {"nTSSimulatorLua_nWorld_GetNumTilesY", 0x5658f0, 32, 0xd607e590, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::GetNumTilesY)},
    {"nTSSimulatorLua_nWorld_GetMinLevel", 0x564520, 32, 0xf9b178c5, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::GetMinLevel)},
    {"nTSSimulatorLua_nWorld_GetMaxLevel", 0x564190, 32, 0xd49a1e01, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::GetMaxLevel)},
    {"nTSSimulatorLua_nWorld_GetNumLevels", 0x565590, 32, 0x7a436918, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::GetNumLevels)},
    {"nTSSimulatorLua_nWorld_GetObjectTile", 0x566230, 32, 0x43ef05c3, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::GetObjectTile)},
    {"nTSSimulatorLua_nWorld_GetObjectTiles", 0x5662f0, 32, 0x16278987, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::GetObjectTiles)},
    {"nTSSimulatorLua_nWorld_GetObjectLocation", 0x566030, 32, 0xab31fb1c, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::GetObjectLocation)},
    {"nTSSimulatorLua_nWorld_GetObjectsOnTile", 0x5666e0, 32, 0xe9315e76, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::GetObjectsOnTile)},
    {"nTSSimulatorLua_nWorld_FindLocationForObject", 0x560c60, 32, 0xc09904ab, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::FindLocationForObject)},
    {"nTSSimulatorLua_nWorld_GetTerrainElevationForObject", 0x568af0, 32, 0x2aed759b, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::GetTerrainElevationForObject)},
    {"nTSSimulatorLua_nWorld_GetTerrainElevationForXY", 0x568bf0, 32, 0xf75188af, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::GetTerrainElevationForXY)},
    {"nTSSimulatorLua_nWorld_GetWaterElevationForObject", 0x5699a0, 32, 0x141213c0, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::GetWaterElevationForObject)},
    {"nTSSimulatorLua_nWorld_GetWaterElevationForXY", 0x569aa0, 32, 0xf75188af, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::GetWaterElevationForXY)},
    {"nTSSimulatorLua_nWorld_MoveObjectToLocation", 0x56c480, 32, 0xfe10dc8c, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::MoveObjectToLocation)},
    {"nTSSimulatorLua_nWorld_IsPoolOnTile", 0x56ba70, 32, 0x40b0dc68, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::IsPoolOnTile)},
    {"nTSSimulatorLua_nWorld_IsWaterOnTile", 0x56be30, 32, 0x40b0dc68, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::IsWaterOnTile)},
    {"nTSSimulatorLua_nWorld_IsDeckOnTile", 0x56b3a0, 32, 0x40b0dc68, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::IsDeckOnTile)},
    {"nTSSimulatorLua_nWorld_IsWaterOnEntireTile", 0x56bdb0, 32, 0x40b0dc68, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::IsWaterOnEntireTile)},
    {"nTSSimulatorLua_nWorld_GetSnowAccumulationLevelOnTile", 0x567c90, 32, 0x5a0f8e09, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::GetSnowAccumulationLevelOnTile)},
    {"nTSSimulatorLua_nWorld_IsWallBetweenPoints", 0x569840, 32, 0xa083239f, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::IsWallBetweenPoints)},
    {"nTSSimulatorLua_nWorld_IsBeachLocation", 0x563200, 32, 0x2defefd5, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::IsBeachLocation)},
    {"nTSSimulatorLua_nWorld_SetLotImposterDirty", 0x570b20, 32, 0x24714225, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::SetLotImposterDirty)},
    {"nTSSimulatorLua_nWorld_MoveObjectToWallLocation", 0x56c5f0, 32, 0x0a409021, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::MoveObjectToWallLocation)},
    {"nTSSimulatorLua_nWorld_CanMoveObjectToLocation", 0x55f270, 32, 0x75018cc2, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::CanMoveObjectToLocation)},
    {"nTSSimulatorLua_nWorld_GetRoomOnSideOfWall", 0x5674b0, 32, 0xee15567d, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::GetRoomOnSideOfWall)},
    {"nTSSimulatorLua_nWorld_GetNumWallSections", 0x565970, 32, 0x7cf8e541, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::GetNumWallSections)},
    {"nTSSimulatorLua_nWorld_GetTileOnSideOfWall", 0x568cb0, 32, 0x42984855, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::GetTileOnSideOfWall)},
    {"nTSSimulatorLua_nWorld_GetOrientationAwayFromWallSide", 0x5668d0, 32, 0xa75cbaba, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::GetOrientationAwayFromWallSide)},
    {"nTSSimulatorLua_nWorld_GetRoomAtLocation", 0x5673c0, 32, 0x7b655ab1, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::GetRoomAtLocation)},
    {"nTSSimulatorLua_nWorld_GetLoadBearingRoomAtLocation", 0x563650, 32, 0x7b655ab1, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::GetLoadBearingRoomAtLocation)},
    {"nTSSimulatorLua_nWorld_IsLoadWallBetweenPoints", 0x563740, 32, 0xa083239f, reinterpret_cast<void *>(&nTSSimulatorLua::nWorld::IsLoadWallBetweenPoints)},
};
REGISTER_HOOKS(kHooks);

} // namespace
