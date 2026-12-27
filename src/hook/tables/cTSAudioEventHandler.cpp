// cTSAudioEventHandler (src/audio/cTSAudioEventHandler.h, lane 261225n): the factory; every handler is ours, and the rest
// is in effect through it.
#include "audio/cTSAudioEventHandler.h"
#include "hook/hooks.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSAudioEventHandler_Create", 0x2136d9, 32, 0x867cf43b, reinterpret_cast<void *>(&cTSAudioEventHandler::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
