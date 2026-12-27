#include "hook/hooks.h"
#include "ui/cTSToolTipManager.h"

namespace {

const HookSpec kHooks[] = {
    {"FitTextAndShiftSiblings", 0x741a0c, 32, 0x07184ca7, reinterpret_cast<void *>(&FitTextAndShiftSiblings)},
    {"SetWindowUint32Property", 0xb6e230, 32, 0x20b6e292, reinterpret_cast<void *>(&SetWindowUint32Property)},
};
REGISTER_HOOKS(kHooks);

} // namespace
