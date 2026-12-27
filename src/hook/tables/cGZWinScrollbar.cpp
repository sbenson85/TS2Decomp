#include "hook/hooks.h"
#include "ui/cGZWinScrollbar.h"

namespace {

const HookSpec kHooks[] = {
    {"cGZWinScrollbar_Create", 0x95880d, 32, 0x24461edf, reinterpret_cast<void *>(&cGZWinScrollbar::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
