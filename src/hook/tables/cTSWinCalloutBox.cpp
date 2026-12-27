#include "hook/hooks.h"
#include "ui/cTSWinCalloutBox.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSWinCalloutBox_Create", 0xb6b5d0, 32, 0x79e40bc7, reinterpret_cast<void *>(&cTSWinCalloutBox::Create)},
    {"cTSWinMultiIconCalloutBox_Create", 0xb6d340, 32, 0x42f84040, reinterpret_cast<void *>(&cTSWinMultiIconCalloutBox::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
