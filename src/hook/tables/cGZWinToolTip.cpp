#include "hook/hooks.h"
#include "ui/cGZWinToolTip.h"

namespace {

const HookSpec kHooks[] = {
    {"cGZWinToolTip_Construct", 0x960b37, 32, 0xcd526de6,
     reinterpret_cast<void *>(&cGZWinToolTipAdapters::Construct)},
    {"GZWinDrawBufferRectOutline", 0x9ce130, 32, 0xf31f5197,
     reinterpret_cast<void *>(&GZWinDrawBufferRectOutline)},
};
REGISTER_HOOKS(kHooks);

} // namespace
