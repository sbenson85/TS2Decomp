#include "hook/hooks.h"
#include "world/PropertySetKeyIO.h"

namespace {

const HookSpec kHooks[] = {
    {"ReadResourceKeyFromPropertySet", 0xb42460, 32, 0xdbb7e7fa, reinterpret_cast<void *>(&ReadResourceKeyFromPropertySet)},
    {"WriteResourceKeyToPropertySet", 0xb42750, 32, 0x42948e6a, reinterpret_cast<void *>(&WriteResourceKeyToPropertySet)},
};
REGISTER_HOOKS(kHooks);

} // namespace
