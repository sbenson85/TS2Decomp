#include "compgeom/LookMatrix.h"
#include "hook/hooks.h"
#include "sg/cTSCameraMouseController.h"
#include "sg/cTSCameraSmoothValue.h"

namespace {

using A = cTSCameraMouseControllerAdapters;
using Self = cTSCameraMouseController;
using Registry = cTSCameraMouseControllerRegistry;

// cTSCameraMouseController (lane 261127d): the mouse orbit camera. The factory (also stored by src/rz/COMDirectorData.cpp
// as the class's factory RVA), the constructor and the destructor (both also called by the Maya camera's) are ours; the
// bodies below are reached through the class's vtables and the vtordisp thunks (each delivers the static `this` the
// adapter takes, src/sg/cTSCameraMouseController.h). Not hooked: the thunks; the behaviour face's other slots stay the
// template's (the generic class's hooks or folded bodies).
const HookSpec kHooks[] = {
    {"cTSCameraMouseController_Constructor", 0xcbf920, 32, 0x4bc92dc6, const_cast<void *>(CameraMouseControllerConstructor())},
    {"cTSCameraMouseController_Destructor", 0xcbfad0, 32, 0xd25212f0, const_cast<void *>(CameraMouseControllerDestructor())},
    {"cTSCameraMouseController_DeletingDestructor", 0xcbfb80, 32, 0x06812fd1, reinterpret_cast<void *>(&A::Delete)},
    {"cTSCameraMouseController_Create", 0xcc02a0, 32, 0xec2a3493, reinterpret_cast<void *>(&Self::Create)},
    // The registry and the behaviour face.
    {"cTSCameraMouseController_RegistryFor", 0xcc0660, 32, 0xa72aa264, reinterpret_cast<void *>(&Registry::RegistryFor)},
    {"cTSCameraMouseController_RegisterEvents", 0xcbf730, 32, 0xaf154abc, reinterpret_cast<void *>(&Registry::RegisterEvents)},
    {"cTSCameraMouseController_OnQuery", 0xcc0360, 32, 0x07398c1d, reinterpret_cast<void *>(&A::OnQuery)},
    {"cTSCameraMouseController_GetEventCount", 0xcc0570, 32, 0x8ff279cf, reinterpret_cast<void *>(&A::GetEventCount)},
    {"cTSCameraMouseController_GetEventIds", 0xcbfbc0, 32, 0x9f4eb9f1, reinterpret_cast<void *>(&A::GetEventIds)},
    {"cTSCameraMouseController_GetEventAttribute", 0xcbfe40, 32, 0x44150bbb, reinterpret_cast<void *>(&A::GetEventAttribute)},
    // Own slots 3-9 (+0).
    {"cTSCameraMouseController_SetTargetPoint", 0xcc0a20, 32, 0xd563be1d, reinterpret_cast<void *>(&A::SetTargetPoint)},
    {"cTSCameraMouseController_SetCurrentPoint", 0xcc0a90, 32, 0x57b21f4a, reinterpret_cast<void *>(&A::SetCurrentPoint)},
    {"cTSCameraMouseController_AimFromDirection", 0xcc0ae0, 32, 0xcab0eb59, reinterpret_cast<void *>(&A::AimFromDirection)},
    {"cTSCameraMouseController_GetCurrentPoint", 0xcc05c0, 28, 0x435be5ae, reinterpret_cast<void *>(&A::GetCurrentPoint)},
    {"cTSCameraMouseController_SetLookPoint", 0xcc09a0, 22, 0xbaa98ab4, reinterpret_cast<void *>(&A::SetLookPoint)},
    {"cTSCameraMouseController_SetEyeOffset", 0xcc09c0, 22, 0x82b057ba, reinterpret_cast<void *>(&A::SetEyeOffset)},
    {"cTSCameraMouseController_FrameNode", 0xcc0770, 32, 0xaae6335f, reinterpret_cast<void *>(&A::FrameNode)},
    // The generic face (+0xe8).
    {"cTSCameraMouseController_CopyParams", 0xcc09e0, 32, 0xf2a639c9, reinterpret_cast<void *>(&A::CopyParams)},
    {"cTSCameraMouseController_Reset", 0xcc0740, 32, 0xc3f2fd52, reinterpret_cast<void *>(&A::Reset)},
    {"cTSCameraMouseController_PlaceOnScene", 0xcc05f0, 32, 0x5193a4b4, reinterpret_cast<void *>(&A::PlaceOnScene)},
    {"cTSCameraMouseController_Update", 0xcc0ce0, 32, 0x1ef0f678, reinterpret_cast<void *>(&A::Update)},
    {"cTSCameraMouseController_RegisterBindings", 0xcbff70, 32, 0x9ef8adf2, reinterpret_cast<void *>(&A::RegisterBindings)},
    // The camera leftovers this lane took (CAM-REST): the smoothed quaternion's step (the first-person camera's) and the
    // look-at rotation (the camera-man controller's and the Sims 1 style motion's).
    {"cTSCameraSmoothQuat_Step", 0x98bca0, 32, 0x80410a31, MemberAddress(&cTSCameraSmoothQuat::Step)},
    {"nGZCompGeom_LookMatrix", 0x1a50c0, 32, 0xb5704743, reinterpret_cast<void *>(&nGZCompGeom::LookMatrix)},
};
REGISTER_HOOKS(kHooks);

} // namespace
