// cTSAudioResourceManager (lane IY, src/audio/cTSAudioResourceManager.h): the factory: every manager is ours.
#include "audio/cTSAudioResourceManager.h"
#include "hook/hooks.h"

namespace {
const HookSpec kHooks[] = {
    {"cTSAudioResourceManager_Create", 0x22c83b, 32, 0xe394dd4e, reinterpret_cast<void *>(&cTSAudioResourceManager::Create)},
};
REGISTER_HOOKS(kHooks);
} // namespace
