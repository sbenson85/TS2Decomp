#include "hook/hooks.h"
#include "ts/SimulatorLuaData.h"
#include "ts/SimulatorLuaHelpers.h"
#include "ts/SimulatorLuaUtilities.h"
#include "ts/cTSLuaBinding.h"

namespace {

// The first four are hooked for the script functions that are still the original's. The rest are the functions of nMessaging, nGameState,
// nBusiness and nDataTable: RegisterSimulatorLibrary (0x56e280) alone reaches them, but by tables in the writable .data section
// (0x10166d8, 0x1016890, 0x10168e4, 0x10168fc), which callers.py can't prove dead. The other script functions of ours need no hook.
const HookSpec kHooks[] = {
    {"nTSLua_PushNewObject", 0xb658b0, 32, 0xf0b3d73e, reinterpret_cast<void *>(&nTSLua::PushNewObject)},
    {"cTSLuaWrapper_Construct", 0xb65840, 24, 0x71a70f35, reinterpret_cast<void *>(&cTSLuaObjectSlotAdapters::Construct)},
    {"nTSSimulatorLua_LuaAssert", 0x56c1d0, 32, 0x3f4d7f3c, reinterpret_cast<void *>(&nTSSimulatorLua::LuaAssert)},
    {"cTSLuaWrapper_PushDescription", 0xb65da0, 23, 0x13f27f47, reinterpret_cast<void *>(&cTSLuaObjectSlotAdapters::PushDescription)},
    {"nTSSimulatorLua_SubscribeMessage", 0x573030, 32, 0x54f41051, reinterpret_cast<void *>(&nTSSimulatorLua::SubscribeMessage)},
    {"nTSSimulatorLua_PostScriptMessage", 0x56ce50, 32, 0xc86c40b1, reinterpret_cast<void *>(&nTSSimulatorLua::PostScriptMessage)},
    {"nTSSimulatorLua_GetLotTripInfo", 0x563e40, 32, 0xebd72d87, reinterpret_cast<void *>(&nTSSimulatorLua::GetLotTripInfo)},
    {"nTSSimulatorLua_GetTransitionsEnabled", 0x569350, 32, 0x7703d617, reinterpret_cast<void *>(&nTSSimulatorLua::GetTransitionsEnabled)},
    {"nTSSimulatorLua_GetSaveLotEnabled", 0x5677a0, 32, 0xb0aec735, reinterpret_cast<void *>(&nTSSimulatorLua::GetSaveLotEnabled)},
    {"nTSSimulatorLua_GetCurrentState", 0x5620c0, 32, 0xdc9ad3a1, reinterpret_cast<void *>(&nTSSimulatorLua::GetCurrentState)},
    {"nTSSimulatorLua_GetInstalledEps", 0x562f70, 32, 0xae216993, reinterpret_cast<void *>(&nTSSimulatorLua::GetInstalledEps)},
    {"nTSSimulatorLua_IsEpInstalled", 0x56b420, 32, 0x1aa188e3, reinterpret_cast<void *>(&nTSSimulatorLua::IsEpInstalled)},
    {"nTSSimulatorLua_GetGameProperty", 0x567110, 32, 0xc873dc45, reinterpret_cast<void *>(&nTSSimulatorLua::GetGameProperty)},
    {"nTSSimulatorLua_SetGameProperty", 0x571580, 32, 0x5d865a1a, reinterpret_cast<void *>(&nTSSimulatorLua::SetGameProperty)},
    {"nTSSimulatorLua_LotHasBusiness", 0x56c0a0, 32, 0x0afe97aa, reinterpret_cast<void *>(&nTSSimulatorLua::LotHasBusiness)},
    {"nTSSimulatorLua_CreateBusiness", 0x55fa20, 32, 0xa96b81d8, reinterpret_cast<void *>(&nTSSimulatorLua::CreateBusiness)},
    {"nTSSimulatorLua_RemoveBusiness", 0x56fb70, 32, 0xc9b44812, reinterpret_cast<void *>(&nTSSimulatorLua::RemoveBusiness)},
    {"nTSSimulatorLua_GetObjectTableValue", 0x5695f0, 32, 0x793ef800, reinterpret_cast<void *>(&nTSSimulatorLua::GetObjectTableValue)},
    {"nTSSimulatorLua_GetNeighborTableValue", 0x569580, 32, 0x8c8a4874, reinterpret_cast<void *>(&nTSSimulatorLua::GetNeighborTableValue)},
};
REGISTER_HOOKS(kHooks);

} // namespace
