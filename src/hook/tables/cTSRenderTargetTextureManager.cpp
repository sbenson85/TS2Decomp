// nTSSG::cTSRenderTargetTextureManager (lane 261129g): the factory; everything else, the debug cheat included, is in
// effect through it (src/sg/cTSRenderTargetTextureManager.h).
#include "hook/hooks.h"
#include "sg/cTSRenderTargetTextureManager.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSRenderTargetTextureManager_Create", 0xcbf380, 32, 0xba75f8f6, &nTSSG::cTSRenderTargetTextureManager::Create},
    {"nTSSG_UnregisterCheatIfTestingEnabled", 0xb397b0, 32, 0x4d6a2765, reinterpret_cast<void *>(&nTSSG::UnregisterCheatIfTestingEnabled)},
};
REGISTER_HOOKS(kHooks);

} // namespace
