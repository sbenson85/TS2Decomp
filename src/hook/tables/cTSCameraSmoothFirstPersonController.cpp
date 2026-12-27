#include "hook/hooks.h"
#include "sg/cTSCameraSmoothFirstPersonController.h"

namespace {

using A = cTSCameraSmoothFirstPersonControllerAdapters;

// cTSCameraSmoothFirstPersonController (lane 261124i): the first-person camera. The constructor is ours; the bodies below
// are reached through the class's vtables and the vtordisp thunks (each adapter takes the `this` its body is written for,
// src/sg/cTSCameraSmoothFirstPersonController.h). Not hooked: the thunks, own slot 33 0xb4ef70 (7 bytes; only our vtable
// reaches our body), AdjustPoint (folded 0x300a0), Slot18 (shared_vf_a2264d), and
// GetEventCount 0xb4f1d0 / GetEventAttribute 0xb4e6c0 (the template copy's, hooked in TSBehaviorCopies.cpp).
const HookSpec kHooks[] = {
    {"cTSCameraSmoothFirstPersonController_Constructor", 0xb4df80, 32, 0x1fae64ac,
     const_cast<void *>(CameraSmoothFirstPersonControllerConstructor())},
    {"cTSCameraSmoothFirstPersonController_DeletingDestructor", 0xb4e3d0, 32, 0xac93ce0d, reinterpret_cast<void *>(&A::Delete)},
    {"cTSCameraSmoothFirstPersonController_QueryInterface", 0xb4f260, 32, 0x87602a09, reinterpret_cast<void *>(&A::QueryInterface)},
    {"cTSCameraSmoothFirstPersonController_OnEvent", 0xb4eca0, 32, 0x337de336, reinterpret_cast<void *>(&A::OnEvent)},
    {"cTSCameraSmoothFirstPersonController_OnQuery", 0xb4ee40, 32, 0x107da3e8, reinterpret_cast<void *>(&A::OnQuery)},
    {"cTSCameraSmoothFirstPersonController_GetEventIds", 0xb4e440, 32, 0x9f4eb9f1, reinterpret_cast<void *>(&A::GetEventIds)},
    {"cTSCameraSmoothFirstPersonController_RegistryFor", 0xb4f2a0, 32, 0x3d95e1af,
     reinterpret_cast<void *>(&cTSCameraSmoothFirstPersonControllerRegistry::RegistryFor)},
    // Own slots 16-31.
    {"cTSCameraSmoothFirstPersonController_SaveBookmark", 0xb4f740, 32, 0xd30a2418, reinterpret_cast<void *>(&A::SaveBookmark)},
    {"cTSCameraSmoothFirstPersonController_RestoreBookmark", 0xb4f630, 32, 0x2c5e3e7d, reinterpret_cast<void *>(&A::RestoreBookmark)},
    {"cTSCameraSmoothFirstPersonController_StepTranslation", 0xb504a0, 32, 0xe5a379ab, reinterpret_cast<void *>(&A::StepTranslation)},
    {"cTSCameraSmoothFirstPersonController_StepOrientation", 0xb50930, 32, 0xf844d7a7, reinterpret_cast<void *>(&A::StepOrientation)},
    {"cTSCameraSmoothFirstPersonController_StepSmoothers", 0xb503e0, 32, 0xf7f907cb, reinterpret_cast<void *>(&A::StepSmoothers)},
    {"cTSCameraSmoothFirstPersonController_ApplyToViewer", 0xb509c0, 32, 0x13840e9d, reinterpret_cast<void *>(&A::ApplyToViewer)},
    {"cTSCameraSmoothFirstPersonController_SetMouseLook", 0xb50190, 13, 0xec019727, reinterpret_cast<void *>(&A::SetMouseLook)},
    {"cTSCameraSmoothFirstPersonController_SetMouseCapture", 0xb50220, 28, 0x8aa0f8dc, reinterpret_cast<void *>(&A::SetMouseCapture)},
    {"cTSCameraSmoothFirstPersonController_UpdateMouseCapture", 0xb50880, 32, 0x889569e7,
     reinterpret_cast<void *>(&A::UpdateMouseCapture)},
    {"cTSCameraSmoothFirstPersonController_SetLookOrientation", 0xb501a0, 32, 0xf4378ca2,
     reinterpret_cast<void *>(&A::SetLookOrientation)},
    {"cTSCameraSmoothFirstPersonController_GetLookOrientation", 0xb4f1b0, 17, 0x598296d3,
     reinterpret_cast<void *>(&A::GetLookOrientation)},
    {"cTSCameraSmoothFirstPersonController_SetHeading", 0xb50130, 32, 0x8579e199, reinterpret_cast<void *>(&A::SetHeading)},
    {"cTSCameraSmoothFirstPersonController_SetPitch", 0xb50250, 32, 0xf2e054b7, reinterpret_cast<void *>(&A::SetPitch)},
    {"cTSCameraSmoothFirstPersonController_ApplyHeadingPitch", 0xb507f0, 32, 0xdbc5d5e9, reinterpret_cast<void *>(&A::ApplyHeadingPitch)},
    {"cTSCameraSmoothFirstPersonController_SetPlaced", 0xb4fb40, 19, 0x3a50e454, reinterpret_cast<void *>(&A::SetPlaced)},
    {"cTSCameraSmoothFirstPersonController_SetVelocitySensitivity", 0xb502b0, 32, 0x1e793e3a,
     reinterpret_cast<void *>(&A::SetVelocitySensitivity)},
    // The message faces.
    {"cTSCameraSmoothFirstPersonController_DoMessage", 0xb4e8a0, 32, 0x5d65613e, reinterpret_cast<void *>(&A::DoMessage)},
    {"cTSCameraSmoothFirstPersonController_DoMessage2", 0xb4e910, 32, 0x2d03f8bf, reinterpret_cast<void *>(&A::DoMessage2)},
    // The generic controller's face.
    {"cTSCameraSmoothFirstPersonController_Init", 0xb4ef80, 32, 0xb073911d, reinterpret_cast<void *>(&A::Init)},
    {"cTSCameraSmoothFirstPersonController_Shutdown", 0xb502e0, 32, 0x03db49fb, reinterpret_cast<void *>(&A::Shutdown)},
    {"cTSCameraSmoothFirstPersonController_CopyParams", 0xb4fb60, 32, 0xe2f606c6, reinterpret_cast<void *>(&A::CopyParams)},
    {"cTSCameraSmoothFirstPersonController_EnableMessages", 0xb4f970, 32, 0xbaafa258, reinterpret_cast<void *>(&A::EnableMessages)},
    {"cTSCameraSmoothFirstPersonController_Reset", 0xb4f410, 32, 0xe938a0e4, reinterpret_cast<void *>(&A::Reset)},
    {"cTSCameraSmoothFirstPersonController_Update", 0xb50350, 32, 0x8ddaa2cc, reinterpret_cast<void *>(&A::Update)},
    {"cTSCameraSmoothFirstPersonController_SaveState", 0xb4f7a0, 32, 0xf948aac9, reinterpret_cast<void *>(&A::SaveState)},
    {"cTSCameraSmoothFirstPersonController_LoadState", 0xb4f0c0, 32, 0xf23c076a, reinterpret_cast<void *>(&A::LoadState)},
};

REGISTER_HOOKS(kHooks);

} // namespace


