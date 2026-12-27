#include "hook/hooks.h"
#include "sg/cSceneManager.h"

namespace {

// The COM factory of class 0x69512c6d: every scene manager is ours, so the class's slots are in effect through callers
// (src/sg/cSceneManager.h).
const HookSpec kHooks[] = {
    {"nTSSG_cSceneManager_Create", 0x2be660, 32, 0x317bb799, reinterpret_cast<void *>(&nTSSG::cSceneManager::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
