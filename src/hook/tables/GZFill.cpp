#include "gz/GZFill.h"
#include "hook/hooks.h"

namespace {

const HookSpec kHooks[] = {
    {"GZFillDwords", 0x1b2d0a, 17, 0xb0ff9e97, reinterpret_cast<void *>(&GZFillDwords)},
};
REGISTER_HOOKS(kHooks);

} // namespace
