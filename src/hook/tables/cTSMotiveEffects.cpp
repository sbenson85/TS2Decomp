#include "hook/hooks.h"
#include "ts/cTSMotiveEffects.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSMotiveEffects_Construct", 0x5b0490, 32, 0x45dcbd33, reinterpret_cast<void *>(&cTSMotiveEffectsAdapters::Construct)},
    {"cTSMotiveEffects_Destruct", 0x5b04f0, 32, 0x29cbf129, reinterpret_cast<void *>(&cTSMotiveEffectsAdapters::Destruct)},
};
REGISTER_HOOKS(kHooks);

} // namespace
