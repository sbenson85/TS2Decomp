#include "hook/hooks.h"
#include "ts/cTSUserToolGardenPlot.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSUserToolGardenPlot_Create", 0x6b431d, 32, 0x5ad450e7,
     reinterpret_cast<void *>(&cTSUserToolGardenPlot::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
