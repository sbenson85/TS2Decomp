#include "hook/hooks.h"
#include "world/GlobalMenuSim.h"

namespace {

const HookSpec kHooks[] = {
    {"ClearGlobalMenuSim", 0x4519b0, 11, 0x5da70ed9, reinterpret_cast<void *>(&ClearGlobalMenuSim)},
};
REGISTER_HOOKS(kHooks);

} // namespace
