// Hooks for nTSSG::cWallManager (src/sg/cWallManager.cpp), lane 261212o (WL-W2c1).
// The director factory (0x300c70) and the constructor (0x2fdfe0) build our class so every manager carries our vtables;
// the slots, destructors and container helpers are in effect through callers.
#include "hook/hooks.h"
#include "sg/cWallManager.h"

namespace {

const HookSpec kHooks[] = {
    {"nTSSG_cWallManager_Create", 0x300c70, 32, 0x77f5168b, reinterpret_cast<void *>(&nTSSG::cWallManager::Create)},
    {"nTSSG_cWallManager_cWallManager", 0x2fdfe0, 32, 0x32715829,
     reinterpret_cast<void *>(&nTSSG::cWallManagerAdapters::Construct)},
};
REGISTER_HOOKS(kHooks);

} // namespace
