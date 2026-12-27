#include "hook/hooks.h"
#include "ui/cTSUIAcceleratorManager.h"

namespace {

const HookSpec kHooks[] = {
    {"FUN_a0724342", 0x724342, 32, 0x9c4b1a7d, reinterpret_cast<void *>(&cTSUIAcceleratorManagerAdapters::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
