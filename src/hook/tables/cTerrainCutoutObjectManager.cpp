// Hooks for nTSSG::cTerrainCutoutObjectManager (src/sg/cTerrainCutoutObjectManager.cpp), lane 261206z: the standalone
// shape. The factory (0x32ed60, registered by address with the COM director) and the constructor (0x32e850, called only
// by the factory) build our class, so every manager carries our vtables; its slots, DoMessage, the helper and the
// destructors are reached only through those (in effect through callers, trapped by tools/callers.py --write-traps).
#include "hook/hooks.h"
#include "sg/cTerrainCutoutObjectManager.h"

namespace {

using nTSSG::cTerrainCutoutObjectManager;
using nTSSG::cTerrainCutoutObjectManagerAdapters;

const HookSpec kHooks[] = {
    {"nTSSG_cTerrainCutoutObjectManager_Construct", 0x32e850, 32, 0x48230601, reinterpret_cast<void *>(&cTerrainCutoutObjectManagerAdapters::Construct)},
    {"nTSSG_cTerrainCutoutObjectManager_Create", 0x32ed60, 32, 0xb28a271f, reinterpret_cast<void *>(&cTerrainCutoutObjectManager::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
