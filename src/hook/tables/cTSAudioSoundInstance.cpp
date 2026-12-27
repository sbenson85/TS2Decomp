// cTSAudioSoundInstance (lane 261222zq, src/audio/cTSAudioSoundInstance.h): the factory (every instance is ours; the rest
// is in effect through it), the class operator delete (also the unwind funclet 0xd21f2b's) and new, and the audio services'
// getters that other original code calls (src/audio/cTSAudioSoundInstanceServices.h).
#include "audio/cTSAudioSoundInstance.h"
#include "audio/cTSAudioSoundInstanceServices.h"
#include "hook/hooks.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSAudioSoundInstance_Create", 0x22fb09, 32, 0xb318aaf5, reinterpret_cast<void *>(&cTSAudioSoundInstance::Create)},
    {"cTSAudioSoundInstance_OperatorNew", 0x22f2ea, 32, 0x8a081c1d,
     reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&cTSAudioSoundInstance::operator new))},
    {"cTSAudioSoundInstance_OperatorDelete", 0x22f357, 32, 0x79655e0a,
     reinterpret_cast<void *>(static_cast<void (*)(void *, size_t)>(&cTSAudioSoundInstance::operator delete))},
    {"GetCachedAudioResourceManager", 0x23668c, 32, 0xe22e8693, reinterpret_cast<void *>(&GetCachedAudioResourceManager)},
    {"GetCachedAudioAmbienceSystem", 0x236634, 32, 0xce1d7226, reinterpret_cast<void *>(&GetCachedAudioAmbienceSystem)},
    {"GetCachedAudioListener", 0x236660, 32, 0x7adbb163, reinterpret_cast<void *>(&GetCachedAudioListener)},
    {"AcquireAudioResourceManager", 0x213f5c, 32, 0x3049d09d, reinterpret_cast<void *>(&AcquireAudioResourceManager)},
    {"AcquireEsperStatistics", 0x22ee3a, 32, 0x9140a97a, reinterpret_cast<void *>(&AcquireEsperStatistics)},
};
REGISTER_HOOKS(kHooks);

} // namespace
