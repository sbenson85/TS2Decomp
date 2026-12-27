// Hooks for nTSSG::cTerrainSnowManager (src/sg/cTerrainSnowManager.cpp), lane 261212c (WL-4Sc): standalone shape.
// The factory (0x31b280, registered by address with the COM director) and constructor (0x31a9c0, called only by the
// factory) build our class so every manager carries our vtables; all slots, destructors, and private helpers are in
// effect through callers. The class id getter (0x31b2e0) is hooked directly.
#include "hook/hooks.h"
#include "sg/cTerrainSnowManager.h"

namespace {

const HookSpec kHooks[] = {
    {"nTSSG_cTerrainSnowManager_cTerrainSnowManager", 0x31a9c0, 32, 0xca14e402,
     reinterpret_cast<void *>(&nTSSG::cTerrainSnowManagerAdapters::Construct)},
    {"nTSSG_cTerrainSnowManager_Create", 0x31b280, 32, 0x884f3ac6,
     reinterpret_cast<void *>(&nTSSG::cTerrainSnowManager::Create)},
    {"nTSSG_cTerrainSnowManager_ClassId", 0x31b2e0, 6, 0x876d331c,
     reinterpret_cast<void *>(&nTSSG::TerrainSnowManagerClassId)},
};
REGISTER_HOOKS(kHooks);

} // namespace
