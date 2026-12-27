#include "hook/hooks.h"
#include "world/WorldSupportChange.h"

namespace {

const HookSpec kHooks[] = {
    {"nTSWorld_PostObjectSupportChange", 0x5416a0, 32, 0x6a793104, reinterpret_cast<void *>(&nTSWorld::PostObjectSupportChange)},
};
REGISTER_HOOKS(kHooks);

} // namespace
