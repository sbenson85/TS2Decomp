#include "hook/hooks.h"
#include "rz/ServiceGetters.h"
#include "ts/SimulatorLuaDataAccess.h"
#include "ts/SimulatorLuaObjectManager.h"
#include "ts/cTSTradeableRewardsService.h"

namespace {

// What the scripts' object manager, data access functions and commands share with code that is not replaced yet. The functions
// themselves are reached from their tables only (cTSSimulatorLuaCommands.cpp).
constexpr CachedServiceGetterFn kRewardsService =
    &CachedServiceGetter<ts2_rva_10faf90, cTSTradeableRewardsService::kServiceId, cTSTradeableRewardsService::kIid>;

const HookSpec kHooks[] = {
    {"ReachableRoomSet_Construct", 0x55dbc0, 32, 0x65d69375, reinterpret_cast<void *>(&ReachableRoomSetAdapters::Construct)},
    {"ReachableRoomSet_Destruct", 0x55df20, 32, 0xbd15fd59, reinterpret_cast<void *>(&ReachableRoomSetAdapters::Destruct)},
    {"ObjectWordArray_EmplaceReallocate", 0x256300, 32, 0xca3cf7f8,
     reinterpret_cast<void *>(&ObjectWordArrayAdapters::EmplaceReallocate)},
    {"GetCachedTradeableRewardsService", 0xb39160, 32, 0xf6559d67, reinterpret_cast<void *>(kRewardsService)},
};
REGISTER_HOOKS(kHooks);

} // namespace
