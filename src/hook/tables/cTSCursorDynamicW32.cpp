#include "hook/hooks.h"
#include "ui/cTSCursorDynamicW32.h"

namespace {

const HookSpec kHooks[] = {
    {"FUN_a0682cd4", 0x682cd4, 32, 0xf3e0af9c, reinterpret_cast<void *>(&cTSCursorDynamicW32Adapters::Construct)},
};
REGISTER_HOOKS(kHooks);

} // namespace
