#include "hook/hooks.h"
#include "ui/cGZWinPieMenu.h"

namespace {

const HookSpec kHooks[] = {
    {"cGZWinPieMenu_Create", 0x92f7f7, 32, 0x4fc0e870, reinterpret_cast<void *>(&cGZWinPieMenu::Create)},
    {"cGZWinPieMenu_Construct", 0x9696b2, 32, 0x096ce560, reinterpret_cast<void *>(&cGZWinPieMenuAdapters::Construct)},
    {"cGZWinPieMenu_DestroyItem", 0x9697f0, 30, 0x16c91f89, reinterpret_cast<void *>(&cGZWinPieMenuAdapters::DestroyItem)},
};
REGISTER_HOOKS(kHooks);

} // namespace
