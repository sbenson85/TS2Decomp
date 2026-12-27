#include "hook/hooks.h"
#include "sg/SGBehaviorCopies.h"
#include "sg/cCameraEffectsSupport.h"

namespace {

using nTSSG::cCameraEffectsSupportAdapters;

const HookSpec kHooks[] = {
    // The class: the factory makes ours (the constructor, the destructor and every slot are in effect through it).
    {"nTSSG_cCameraEffectsSupport_Create", 0x360dc0, 32, 0xee8641a7, reinterpret_cast<void *>(&cCameraEffectsSupportAdapters::Create)},
    // Its behaviour copy's event registry (the game's copy bodies in SGBehaviorCopies.cpp reach it too).
    {"nTSSG_cCameraEffectsSupport_EventRegistry", 0x361720, 32, 0x7ab8116a,
     reinterpret_cast<void *>(&nGZSceneGraph::behavior_copies::CameraEffectsRegistryFor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
