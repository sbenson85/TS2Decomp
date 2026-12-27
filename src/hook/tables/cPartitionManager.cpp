#include "hook/hooks.h"
#include "world/cPartitionManager.h"

namespace {

using nTSWorld::cPartitionManager;

// Every manager is built by our constructor (the framework's factory and the constructor are hooked), so its slots are
// ours through our vtable; the original's QueryInterface and slots 5 / 6 are hooked as well, for the pointers the game
// keeps to them.
const HookSpec kHooks[] = {
    {"nTSWorld_cPartitionManager_cPartitionManager", 0x813be0, 32, 0x5816c0cf, reinterpret_cast<void *>(&nTSWorld::cPartitionManagerAdapters::Construct)},
    {"nTSWorld_cPartitionManager_Create", 0x815910, 32, 0xc2c8b18f, reinterpret_cast<void *>(&cPartitionManager::Create)},
    {"nTSWorld_cPartitionManager_ClassId", 0x815970, 6, 0x1cb143e4, reinterpret_cast<void *>(&cPartitionManager::ClassId)},
    {"nTSWorld_cPartitionManager_QueryInterface", 0x816c40, 32, 0x40c95b14, reinterpret_cast<void *>(&nTSWorld::cPartitionManagerAdapters::QueryInterface)},
    {"nTSWorld_cPartitionManager_vf5", 0x818900, 31, 0x7ddf056a, reinterpret_cast<void *>(&nTSWorld::cPartitionManagerAdapters::SetBounds)},
    {"nTSWorld_cPartitionManager_vf6", 0x8188e0, 17, 0x4579f7aa, reinterpret_cast<void *>(&nTSWorld::cPartitionManagerAdapters::SetLevels)},
};
REGISTER_HOOKS(kHooks);

} // namespace
