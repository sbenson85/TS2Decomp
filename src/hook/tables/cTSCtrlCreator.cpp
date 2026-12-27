#include "hook/hooks.h"
#include "ui/cTSCtrlCreator.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSCtrlCreator_Create", 0x679077, 32, 0xc88f2f80, reinterpret_cast<void *>(&cTSCtrlCreator::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
