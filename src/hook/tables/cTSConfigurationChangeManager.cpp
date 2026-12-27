#include "hook/hooks.h"
#include "ts/cTSConfigurationChangeManager.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSConfigurationChangeManager_Create", 0xcd62a0, 32, 0xd6de827c,
     reinterpret_cast<void *>(&cTSConfigurationChangeManager::Create)},
    {"cTSConfigurationChangeManager_RegistryFor", 0xcd6c00, 32, 0x92cd9b46,
     reinterpret_cast<void *>(&cTSConfigurationChangeManagerRegistry::RegistryFor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
