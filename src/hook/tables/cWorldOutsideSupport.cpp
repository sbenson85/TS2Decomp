#include "hook/hooks.h"
#include "world/cWorldOutsideSupport.h"

namespace {

const HookSpec kHooks[] = {
    {"cWorldOutsideSupport_Create", 0x81d980, 32, 0x47631bc8, &nTSWorld::cWorldOutsideSupportAdapters::Create},
};
REGISTER_HOOKS(kHooks);

} // namespace
