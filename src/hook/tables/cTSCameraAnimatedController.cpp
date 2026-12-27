#include "hook/hooks.h"
#include "sg/cTSCameraAnimatedController.h"

namespace {

using A = cTSCameraAnimatedControllerAdapters;
using Self = cTSCameraAnimatedController;

// cTSCameraAnimatedController (lane 261127g): the camera an animation drives. The factory, the constructor and the
// destructor are ours; the bodies below are reached through the class's vtables and its vtordisp thunks (each delivers
// the static `this` the adapter takes, src/sg/cTSCameraAnimatedController.h). Not hooked: the thunks (0xcc2206, 0xcc220e,
// 0xcc226c, 0xcc2372), the jump 0xcc2380 to the generic Update (ours), the folded Shutdown, Reset and RegisterBindings;
// every other slot stays the generic class's.
const HookSpec kHooks[] = {
    {"cTSCameraAnimatedController_Constructor", 0xcc1fa0, 32, 0xdd259787,
     const_cast<void *>(CameraAnimatedControllerConstructor())},
    {"cTSCameraAnimatedController_Destructor", 0xcc20e0, 32, 0x04e1fcc0,
     const_cast<void *>(CameraAnimatedControllerDestructor())},
    {"cTSCameraAnimatedController_DeletingDestructor", 0xcc2150, 32, 0xd236ed4e, reinterpret_cast<void *>(&A::Delete)},
    {"cTSCameraAnimatedController_Create", 0xcc2180, 32, 0x98a9400c, reinterpret_cast<void *>(&Self::Create)},
    // The behaviour face (+0x5c).
    {"cTSCameraAnimatedController_QueryInterface", 0xcc2220, 32, 0xd6763a17, reinterpret_cast<void *>(&A::QueryInterface)},
    // The generic face (+0x64).
    {"cTSCameraAnimatedController_EnableMessages", 0xcc2280, 32, 0x8bd2610c, reinterpret_cast<void *>(&A::EnableMessages)},
};
REGISTER_HOOKS(kHooks);

} // namespace
