#include "hook/hooks.h"
#include "ui/cGZWinSpinner.h"

namespace {

const HookSpec kHooks[] = {
    {"cGZWinSpinner_Create", 0x95c851, 32, 0xf7f60c8f, reinterpret_cast<void *>(&cGZWinSpinner::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
