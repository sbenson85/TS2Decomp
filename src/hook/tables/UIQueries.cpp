#include "hook/hooks.h"
#include "ui/UIQueries.h"

namespace {

const HookSpec kHooks[] = {
    {"GetWindowFlagProperty", 0x74360a, 32, 0x9076cc2a, reinterpret_cast<void *>(&GetWindowFlagProperty)},
    {"GetWindowKeyProperty", 0x743505, 32, 0xd65d80de, reinterpret_cast<void *>(&GetWindowKeyProperty)},
    {"FindGlobalSimulationObject", 0x54aaf0, 32, 0xa269bb77, reinterpret_cast<void *>(&FindGlobalSimulationObject)},
};
REGISTER_HOOKS(kHooks);

} // namespace
