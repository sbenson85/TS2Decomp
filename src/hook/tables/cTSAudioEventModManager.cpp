// cTSAudioEventModManager (src/audio/cTSAudioEventModManager.h, lane 261225n): the factory; every manager is ours, and so
// are the event modifiers its Init makes (src/audio/cEventModifiers.h): the rest is in effect through it.
#include "audio/cTSAudioEventModManager.h"
#include "hook/hooks.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSAudioEventModManager_Create", 0x226057, 32, 0x20d19361, reinterpret_cast<void *>(&cTSAudioEventModManager::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
