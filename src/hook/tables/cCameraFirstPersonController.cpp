#include "hook/hooks.h"
#include "sg/cCameraFirstPersonController.h"

namespace {

using A = cCameraFirstPersonControllerAdapters;
using Self = nTSSG::cCameraFirstPersonController;

// nTSSG::cCameraFirstPersonController (lane 261125b): the first-person camera. The factory (also stored by
// src/rz/COMDirectorData.cpp as the class's factory RVA), the constructor, the deleting destructor and the bodies (each
// reached through the class's vtables and the vtordisp thunks, which deliver the static `this` the adapter takes,
// src/sg/cCameraFirstPersonController.h). DoMessage's body 0x35c020 sits inside the function its vtordisp thunk 0x35c013
// starts (the thunk falls into it); hooked at the body, CRC by tools/hookcrc.py, as cCameraBuild's 0x35a420.
// Not hooked here: the thunks; own slot 21 0x35c7d0 (a 5-byte jump to the first-person controller's ApplyToViewer
// 0xb509c0, hooked there; our vtable holds our override).
const HookSpec kHooks[] = {
    {"nTSSG_cCameraFirstPersonController_Constructor", 0x35bdd0, 32, 0xdb8bd2ed,
     const_cast<void *>(CameraFirstPersonControllerConstructor())},
    {"nTSSG_cCameraFirstPersonController_Create", 0x35c0c0, 32, 0x8e744a71, reinterpret_cast<void *>(&Self::Create)},
    // Own slot 15 (+0; the template face's through 0x35bf12).
    {"nTSSG_cCameraFirstPersonController_DeletingDestructor", 0x35bf20, 32, 0xc545b95e,
     reinterpret_cast<void *>(&A::Delete)},
    // FindHead (+0).
    {"nTSSG_cCameraFirstPersonController_FindHead", 0x35c140, 32, 0x523f7f2b, reinterpret_cast<void *>(&A::FindHead)},
    // The message face.
    {"nTSSG_cCameraFirstPersonController_DoMessage", 0x35c020, 32, 0xe7bbc06e,
     reinterpret_cast<void *>(&A::DoMessage2)},
    // The generic face.
    {"nTSSG_cCameraFirstPersonController_Init", 0x35c480, 32, 0x2d88465d, reinterpret_cast<void *>(&A::Init)},
    {"nTSSG_cCameraFirstPersonController_EnableMessages", 0x35c5d0, 32, 0x3d17483d,
     reinterpret_cast<void *>(&A::EnableMessages)},
    {"nTSSG_cCameraFirstPersonController_Reset", 0x35c570, 32, 0xb9c6ded9, reinterpret_cast<void *>(&A::Reset)},
    {"nTSSG_cCameraFirstPersonController_Update", 0x35c6e0, 32, 0xbe510fb6, reinterpret_cast<void *>(&A::Update)},
};

} // namespace

REGISTER_HOOKS(kHooks);
