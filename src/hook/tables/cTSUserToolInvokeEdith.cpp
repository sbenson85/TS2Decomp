#include "hook/hooks.h"
#include "ts/cTSUserToolInvokeEdith.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSUserToolInvokeEdith_Create", 0x685f50, 32, 0x86043736,
     reinterpret_cast<void *>(&cTSUserToolInvokeEdith::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
