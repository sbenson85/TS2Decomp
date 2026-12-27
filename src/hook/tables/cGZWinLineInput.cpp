#include "hook/hooks.h"
#include "ui/cGZWinLineInput.h"

namespace {

const HookSpec kHooks[] = {
    {"cGZWinLineInput_Create", 0x95db2d, 32, 0xbac5ec30, reinterpret_cast<void *>(&cGZWinLineInput::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
