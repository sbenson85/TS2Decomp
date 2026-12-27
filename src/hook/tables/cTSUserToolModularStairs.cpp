#include "hook/hooks.h"
#include "ts/cTSUserToolModularStairs.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSUserToolModularStairs_Create", 0x69a37e, 32, 0x25280a66,
     reinterpret_cast<void *>(&cTSUserToolModularStairs::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
