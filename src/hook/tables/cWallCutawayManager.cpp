// Hooks for nTSSG::cWallCutawayManager (src/sg/cWallCutawayManager.cpp), lanes 261212h/261212m (WL-W2a/b).
// The constructor (0x3cc460, called only by cWallManager slot 3) builds our class so every manager carries our vtable;
// the slots, destructors and every helper are in effect through callers.
#include "hook/hooks.h"
#include "sg/cWallCutawayManager.h"

namespace {

const HookSpec kHooks[] = {
    {"nTSSG_cWallCutawayManager_cWallCutawayManager", 0x3cc460, 32, 0x3cdce19c,
     reinterpret_cast<void *>(&nTSSG::cWallCutawayManagerAdapters::Construct)},
};
REGISTER_HOOKS(kHooks);

} // namespace
