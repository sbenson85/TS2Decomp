#include "hook/hooks.h"
#include "ui/cTSTutorialManager.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSTutorialManager_Create", 0x7232a2, 32, 0x8fe66d18, reinterpret_cast<void *>(&cTSTutorialManager::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
