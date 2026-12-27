#include "hook/hooks.h"
#include "ui/GZWinHelpers.h"

namespace {

const HookSpec kHooks[] = {
    {"GZWinDrawFrame", 0x92ef70, 32, 0x40f27fed, reinterpret_cast<void *>(&GZWinDrawFrame)},
    {"GZWinDrawBevel", 0x92ee00, 32, 0x4af387b4, reinterpret_cast<void *>(&GZWinDrawBevel)},
    {"GZWinShadeColor", 0x92f310, 32, 0x438175af, reinterpret_cast<void *>(&GZWinShadeColor)},
    {"GZWinHideQuiet", 0x9351b9, 32, 0xd2963881, reinterpret_cast<void *>(&GZWinHideQuiet)},
    {"GZWinShowQuiet", 0x935329, 32, 0x19244401, reinterpret_cast<void *>(&GZWinShowQuiet)},
    {"GZWinEnableOnlyFromList", 0x93509c, 32, 0x1841c312, reinterpret_cast<void *>(&GZWinEnableOnlyFromList)},
    {"GZWinEnableOnlyInRange", 0x9350d2, 32, 0xc89abfa7, reinterpret_cast<void *>(&GZWinEnableOnlyInRange)},
    {"GZWinTooltipRequest_Construct", 0x741869, 32, 0xacbdcbf0,
     reinterpret_cast<void *>(&GZWinHelpersAdapters::ConstructTooltipRequest)},
    {"GZWinDrawBevelRect", 0x92bc90, 32, 0x28a5cd6f, reinterpret_cast<void *>(&GZWinDrawBevelRect)},
    {"GZWinDraw9SliceImage", 0x92bd70, 32, 0x0506c97a, reinterpret_cast<void *>(&GZWinDraw9SliceImage)},
};
REGISTER_HOOKS(kHooks);

} // namespace
