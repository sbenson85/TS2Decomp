#include "hook/hooks.h"
#include "sg/cQueryStrategyManager.h"

namespace {

const HookSpec kHooks[] = {
    {"nTSSG_cQueryStrategyManager_Create", 0x2c1010, 32, 0x1d43e4cc, reinterpret_cast<void *>(&nTSSG::cQueryStrategyManager::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
