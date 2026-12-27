#include "hook/hooks.h"
#include "ts/cTSRoute.h"

namespace {

const HookSpec kHooks[] = {
    {"FUN_a04e4010", 0x4e4010, 32, 0x32228d92, reinterpret_cast<void *>(&cTSRoute::Create)},
    {"FUN_a04e5e80", 0x4e5e80, 32, 0x70370c38, reinterpret_cast<void *>(&cTSRoute::RotateFixedPointByOctant)},
};
REGISTER_HOOKS(kHooks);

} // namespace
