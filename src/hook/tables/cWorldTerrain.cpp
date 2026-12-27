#include "hook/hooks.h"
#include "world/cWorldTerrain.h"

namespace {

const HookSpec kHooks[] = {
    {"cWorldTerrain_Create", 0x801f90, 32, 0x062a944c, reinterpret_cast<void *>(&nTSWorld::cWorldTerrain::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
