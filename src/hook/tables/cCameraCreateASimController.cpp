#include "hook/hooks.h"
#include "sg/cCameraCreateASimController.h"

namespace {

using A = cCameraCreateASimControllerAdapters;
using Self = nTSSG::cCameraCreateASimController;

// nTSSG::cCameraCreateASimController (lane 261125b): Create-a-Sim's camera. The factory, the constructor, the deleting
// destructor, the overridden own slots, the private blend members (each called directly by the bodies) and the face
// bodies (reached through the vtordisp thunks, which deliver the static `this` the adapter takes,
// src/sg/cCameraCreateASimController.h). DoMessage's, GetOrientation's and CopyParams' bodies sit inside the function
// their vtordisp thunk starts (0x35e9a7, 0x35f542, 0x35fa58; the thunk falls into the body): hooked at the body, CRC by
// tools/hookcrc.py.
// Not hooked here: the thunks; own slots 1-3 (5-byte jumps into the first-person controller); slots 7 and 10
// (shared_vf_377e0); the class id 0x35ec20 (6 bytes).
const HookSpec kHooks[] = {
    {"nTSSG_cCameraCreateASimController_Constructor", 0x35e670, 32, 0x211a04bd,
     const_cast<void *>(CameraCreateASimControllerConstructor())},
    {"nTSSG_cCameraCreateASimController_Create", 0x35ebc0, 32, 0xda317803, reinterpret_cast<void *>(&Self::Create)},
    // Own slot 15 (+0; the template face's through 0x35e8ee).
    {"nTSSG_cCameraCreateASimController_DeletingDestructor", 0x35e900, 32, 0xd05e0d86,
     reinterpret_cast<void *>(&A::Delete)},
    // Own slots (+0).
    {"nTSSG_cCameraCreateASimController_QueryInterface", 0x35f580, 32, 0x878bcb69,
     reinterpret_cast<void *>(&A::QueryInterface)},
    {"nTSSG_cCameraCreateASimController_OnQuery", 0x35ec70, 32, 0x2750b338, reinterpret_cast<void *>(&A::OnQuery)},
    {"nTSSG_cCameraCreateASimController_StepTranslation", 0x360240, 32, 0x5cc764c4,
     reinterpret_cast<void *>(&A::StepTranslation)},
    {"nTSSG_cCameraCreateASimController_StepOrientation", 0x360270, 32, 0xd76d2ed8,
     reinterpret_cast<void *>(&A::StepOrientation)},
    // The private blend members (+0).
    {"nTSSG_cCameraCreateASimController_BlendFov", 0x35f1e0, 32, 0xa8ea5746, reinterpret_cast<void *>(&A::BlendFov)},
    {"nTSSG_cCameraCreateASimController_BlendZoom", 0x35f410, 32, 0x7282ac66, reinterpret_cast<void *>(&A::BlendZoom)},
    {"nTSSG_cCameraCreateASimController_BlendElevation", 0x35f470, 32, 0xd75fdd63,
     reinterpret_cast<void *>(&A::BlendElevation)},
    {"nTSSG_cCameraCreateASimController_BlendHeading", 0x35f4c0, 32, 0x04bac6d6,
     reinterpret_cast<void *>(&A::BlendHeading)},
    {"nTSSG_cCameraCreateASimController_BlendPosition", 0x35f350, 32, 0x843e6d2e,
     reinterpret_cast<void *>(&A::BlendPosition)},
    {"nTSSG_cCameraCreateASimController_BlendOrientation", 0x35f230, 32, 0x67936d4e,
     reinterpret_cast<void *>(&A::BlendOrientation)},
    // The message face.
    {"nTSSG_cCameraCreateASimController_DoMessage", 0x35e9b0, 32, 0xe14f6125,
     reinterpret_cast<void *>(&A::DoMessage2)},
    // The generic face.
    {"nTSSG_cCameraCreateASimController_Init", 0x35f170, 32, 0xae7cfa03, reinterpret_cast<void *>(&A::Init)},
    {"nTSSG_cCameraCreateASimController_CopyParams", 0x35fa60, 32, 0x2b3e81c9,
     reinterpret_cast<void *>(&A::CopyParams)},
    {"nTSSG_cCameraCreateASimController_EnableMessages", 0x35f750, 32, 0x38fab3ae,
     reinterpret_cast<void *>(&A::EnableMessages)},
    {"nTSSG_cCameraCreateASimController_Reset", 0x35f610, 32, 0x7a46b118, reinterpret_cast<void *>(&A::Reset)},
    {"nTSSG_cCameraCreateASimController_Update", 0x35ff70, 32, 0x1eff797a, reinterpret_cast<void *>(&A::Update)},
    {"nTSSG_cCameraCreateASimController_RegisterBindings", 0x35eb00, 32, 0xb43518a2,
     reinterpret_cast<void *>(&A::RegisterBindings)},
    {"nTSSG_cCameraCreateASimController_GetPosition", 0x35fd10, 32, 0x4d25e6a4,
     reinterpret_cast<void *>(&A::GetPosition)},
    {"nTSSG_cCameraCreateASimController_GetOrientation", 0x35f550, 32, 0x1ae8bfd0,
     reinterpret_cast<void *>(&A::GetOrientation)},
};

} // namespace

REGISTER_HOOKS(kHooks);
