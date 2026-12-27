#include "hook/hooks.h"
#include "sg/LocomotableBeginFollow.h"

namespace {

const HookSpec kHooks[] = {
    {"nTSSG_cLocomotable_BeginFollow", 0x27f720, 32, 0xe122c49e, reinterpret_cast<void *>(&nTSSG::cLocomotableBeginFollowBodies::BeginFollow)},
};
REGISTER_HOOKS(kHooks);

} // namespace
