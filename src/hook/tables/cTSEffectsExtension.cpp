#include "hook/hooks.h"
#include "ts/cTSEffectsExtension.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSEffectsExtension_Create", 0xcc5db0, 32, 0x6c1c6897, reinterpret_cast<void *>(&nGZSceneGraph::cTSEffectsExtension::Create)},
    {"cTSEffectsExtension_Construct", 0xcc50c0, 32, 0x6e8f6b85, reinterpret_cast<void *>(&nGZSceneGraph::cTSEffectsExtensionAdapters::Construct)},
    {"FUN_a0cc53d0", 0xcc53d0, 32, 0x75dc5804, reinterpret_cast<void *>(&nGZSceneGraph::cTSEffectsExtensionAdapters::Destruct)},
    {"cTSEffectsExtension_FindEffectNode", 0xcc5b50, 32, 0x36439b14, reinterpret_cast<void *>(&nGZSceneGraph::cTSEffectsExtensionAdapters::FindEffectNode)},
    {"cTSEffectsExtension_FindRecord", 0xcc4d10, 32, 0x6af1f9c4, reinterpret_cast<void *>(&nGZSceneGraph::cTSEffectsExtensionAdapters::FindRecord)},
    {"cTSEffectsExtension_RemoveRecord", 0xcc4fd0, 32, 0xedde91ef, reinterpret_cast<void *>(&nGZSceneGraph::cTSEffectsExtensionAdapters::RemoveRecord)},
};
REGISTER_HOOKS(kHooks);

} // namespace
