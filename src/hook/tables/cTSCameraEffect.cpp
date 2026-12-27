#include "hook/hooks.h"
#include "ts/cTSCameraEffect.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSCameraEffect_Create", 0xc08b90, 32, 0xc92875c2, reinterpret_cast<void *>(&cTSCameraEffect::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
