#include "hook/hooks.h"
#include "rz/cRZMessage2NetStandard.h"

namespace {

const HookSpec kHooks[] = {
    {"cRZMessage2NetStandard_Create", 0x1c053f, 32, 0xc893c69b, reinterpret_cast<void *>(&cRZMessage2NetStandard::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
