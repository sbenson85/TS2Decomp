#include "hook/hooks.h"
#include "ui/cTSWinActionQueueIcon.h"

#pragma comment(linker, "/include:??0cTSWinActionQueueIcon@@QAE@XZ")

// An icon of the action queue: with its constructor every object carries our tables. The game's queue (0x6c8a1e) makes them.
namespace {

const HookSpec kHooks[] = {
    {"cTSWinActionQueueIcon_ctor", 0x7ad3c6, 32, 0xe0b2cdb5, const_cast<uint8_t *>(&cTSWinActionQueueIcon_Constructor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
