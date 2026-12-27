#include "hook/hooks.h"
#include "ui/WinGenHelpers.h"

namespace {

const HookSpec kHooks[] = {
    {"QueryWinGen", 0xb6e560, 32, 0xd6f844c4, reinterpret_cast<void *>(&QueryWinGen)},
    {"SetWinGenFlag", 0xb6e440, 32, 0xbdb14ad3, reinterpret_cast<void *>(&SetWinGenFlag)},
    {"SetWinGenGutters", 0xb6e4c0, 32, 0xbdb14ad3, reinterpret_cast<void *>(&SetWinGenGutters)},
};
REGISTER_HOOKS(kHooks);

} // namespace
