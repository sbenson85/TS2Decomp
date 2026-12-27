#include "hook/hooks.h"
#include "ts/cTSRouteManager.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSRouteManager_Create", 0x457680, 32, 0xd0ddf6a7, &cTSRouteManagerAdapters::Create},
};
REGISTER_HOOKS(kHooks);

} // namespace
