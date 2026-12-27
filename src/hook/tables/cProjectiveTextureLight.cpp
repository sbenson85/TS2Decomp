#include "hook/hooks.h"
#include "sg/cProjectiveTextureLight.h"

namespace {

// The projective texture light's constructor (our compiler's, by its /alternatename name in
// src/sg/cProjectiveTextureLight.cpp): cShadowManager::MakeStaticShadow calls ours directly and Clone is ours, so the
// hook is for any other caller; the game's vtables of the class are stored by nothing that runs.
const HookSpec kHooks[] = {
    {"nTSSG_cProjectiveTextureLight_Construct", 0x3a40d0, 32, 0xf39c61bb, const_cast<uint8_t *>(&cProjectiveTextureLight_Constructor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
