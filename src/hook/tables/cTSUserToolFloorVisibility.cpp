#include "hook/hooks.h"
#include "ts/cTSUserToolFloorVisibility.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSUserToolFloorVisibility_Create", 0x699b49, 32, 0xac99b352,
     reinterpret_cast<void *>(&cTSUserToolFloorVisibility::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
