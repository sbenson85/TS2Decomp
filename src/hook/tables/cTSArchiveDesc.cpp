// cTSArchiveDesc (src/ts/cTSArchiveDesc.h, the game's vtables 0xdcdeec and 0xdcdf08). The COM factory is the class's only
// builder, so every object carries our vtables and the slots are reached only through them.
#include "hook/hooks.h"
#include "ts/cTSArchiveDesc.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSArchiveDesc_Create", 0x4f0280, 32, 0x2af4be8a, reinterpret_cast<void *>(&cTSArchiveDesc::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
