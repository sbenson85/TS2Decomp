#include "hook/hooks.h"
#include "ts/cTSUserToolFireplace.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSUserToolFireplace_Create", 0x69d44c, 32, 0x42c2b021,
     reinterpret_cast<void *>(&cTSUserToolFireplace::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
