#include "hook/hooks.h"
#include "ui/cTSUIKeyboardAndMouseRouter.h"

namespace {

const HookSpec kHooks[] = {
    {"FUN_a0741818", 0x741818, 32, 0x0e93ac2b, reinterpret_cast<void *>(&cTSUIKeyboardAndMouseRouterAdapters::Construct)},
    {"cTSUIKeyboardAndMouseRouter_Attach", 0x741eff, 32, 0x9c626085, MemberAddress<&cTSUIKeyboardAndMouseRouter::Attach>()},
};
REGISTER_HOOKS(kHooks);

} // namespace
