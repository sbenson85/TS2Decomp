#include "hook/hooks.h"
#include "sg/CompositedTextureFactories.h"

namespace {

// lane 261115f (row LT3b4)
const HookSpec kHooks[] = {
    {"nTSSG_BuildCompositeMaterialName", 0xbaad60, 32, 0xf86ba762,
     reinterpret_cast<void *>(&nTSSG::BuildCompositeMaterialName)},
    {"nTSSG_ResolveMaterialTextureNames", 0xbacc80, 32, 0x1a87797a,
     reinterpret_cast<void *>(&nTSSG::ResolveMaterialTextureNames)},
    {"nTSSG_TextureImageExists", 0xbae8c0, 32, 0x1578d025, reinterpret_cast<void *>(&nTSSG::TextureImageExists)},
    {"nTSSG_BuildMaterialCompositeTextures", 0xbad8f0, 32, 0x7ba4fd89,
     reinterpret_cast<void *>(&nTSSG::BuildMaterialCompositeTextures)},
    // lane 261115g (row LT3b5)
    {"nTSSG_BuildCompositeMaterialTextures", 0xbab290, 32, 0x55507dea,
     reinterpret_cast<void *>(&nTSSG::BuildCompositeMaterialTextures)},
};
REGISTER_HOOKS(kHooks);

} // namespace
