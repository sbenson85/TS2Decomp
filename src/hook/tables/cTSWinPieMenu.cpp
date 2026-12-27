#include "hook/hooks.h"
#include "ui/cTSWinPieMenu.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSWinPieMenu_Create", 0x5c80ff, 32, 0xdc5c94b3, reinterpret_cast<void *>(&cTSWinPieMenu::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
