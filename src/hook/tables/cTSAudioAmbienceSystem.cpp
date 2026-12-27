// cTSAudioAmbienceSystem (lane KF, src/audio/cTSAudioAmbienceSystem.h): the factory: every system is ours.
#include "audio/cTSAudioAmbienceSystem.h"
#include "hook/hooks.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSAudioAmbienceSystem_Create", 0x22460b, 32, 0xcbecd467, reinterpret_cast<void *>(&cTSAudioAmbienceSystem::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
