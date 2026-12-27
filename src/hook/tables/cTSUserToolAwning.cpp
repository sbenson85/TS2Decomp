#include "hook/hooks.h"
#include "ts/cTSUserToolAwning.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSUserToolAwning_Create", 0x6982e6, 32, 0xd5d5f090,
     reinterpret_cast<void *>(&cTSUserToolAwning::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
