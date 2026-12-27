#include "hook/hooks.h"
#include "ui/cTSUIPauseIndicator.h"

namespace {

const HookSpec kHooks[] = {
    {"FUN_a0774b40", 0x774b40, 32, 0x3aa72cc3, reinterpret_cast<void *>(&cTSUIPauseIndicatorAdapters::Construct)},
};
REGISTER_HOOKS(kHooks);

} // namespace
