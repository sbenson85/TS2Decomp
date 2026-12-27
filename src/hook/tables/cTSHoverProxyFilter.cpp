#include "hook/hooks.h"
#include "ui/cTSHoverProxyFilter.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSHoverProxyFilter_Construct", 0x7417fb, 29, 0x9149e8f1, reinterpret_cast<void *>(&cTSHoverProxyFilterAdapters::Construct)},
};
REGISTER_HOOKS(kHooks);

} // namespace
