#include "hook/hooks.h"
#include "sg/cTSCameraControllerManager.h"
#include "ts/TSBehaviorCopies.h"

namespace {

const HookSpec kHooks[] = {
    // The class: the factory makes ours (the constructor, the destructors and every slot are in effect through it).
    {"cTSCameraControllerManager_Create", 0xcc3040, 32, 0xa3aa615c,
     reinterpret_cast<void *>(&cTSCameraControllerManagerAdapters::Create)},
    // Its behaviour copy's event registry (the game's copy bodies in TSBehaviorCopies.cpp reach it too).
    {"cTSCameraControllerManager_EventRegistry", 0xcc3550, 32, 0x3c937b7a,
     reinterpret_cast<void *>(&nTS::behavior_copies::CameraControllerManagerRegistryFor)},
    // GetEventIds (slot 13): one body for the manager and its behaviour template's own table (single family).
    {"cTSCameraControllerManager_GetEventIds", 0xcc2a00, 32, 0x9f4eb9f1,
     reinterpret_cast<void *>(&cTSCameraControllerManagerAdapters::GetEventIds)},
};
REGISTER_HOOKS(kHooks);

} // namespace
