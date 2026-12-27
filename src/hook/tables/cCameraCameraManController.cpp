#include "hook/hooks.h"
#include "sg/cCameraCameraManController.h"

namespace {

using A = cCameraCameraManControllerAdapters;
using Self = nTSSG::cCameraCameraManController;

// nTSSG::cCameraCameraManController (lane 261125b): the camera man (a cheat's camera). The factory (also stored by
// src/rz/COMDirectorData.cpp as the class's factory RVA), the constructor, the deleting destructor, the overridden own
// slots, the private members (each called directly by the bodies) and the face bodies (reached through the vtordisp
// thunks, which deliver the static `this` the adapter takes, src/sg/cCameraCameraManController.h). DoMessage's body
// 0x35cde0 sits inside the function its vtordisp thunk 0x35cdd3 starts (the thunk falls into it); hooked at the body,
// CRC by tools/hookcrc.py, as cCameraFirstPersonController's 0x35c020.
// Not hooked here: the thunks; own slot 3 0x35d220 (a 5-byte jump into the first-person controller); slots 7 and 10
// (shared_vf_377e0); the class id 0x35cf70 (6 bytes).
const HookSpec kHooks[] = {
    {"nTSSG_cCameraCameraManController_Constructor", 0x35c7e0, 32, 0xbf308554,
     const_cast<void *>(CameraCameraManControllerConstructor())},
    {"nTSSG_cCameraCameraManController_Create", 0x35cf10, 32, 0x8dbaa07b, reinterpret_cast<void *>(&Self::Create)},
    // Own slot 15 (+0; the template face's through 0x35c9ab).
    {"nTSSG_cCameraCameraManController_DeletingDestructor", 0x35c9c0, 32, 0x67f01cb0,
     reinterpret_cast<void *>(&A::Delete)},
    // Own slots (+0).
    {"nTSSG_cCameraCameraManController_SaveBookmark", 0x35dad0, 32, 0x8c18e927,
     reinterpret_cast<void *>(&A::SaveBookmark)},
    {"nTSSG_cCameraCameraManController_RestoreBookmark", 0x35da70, 32, 0x81a85a8b,
     reinterpret_cast<void *>(&A::RestoreBookmark)},
    {"nTSSG_cCameraCameraManController_AdjustPoint", 0x35cae0, 32, 0x7fe38ccb,
     reinterpret_cast<void *>(&A::AdjustPoint)},
    // The private members (+0).
    {"nTSSG_cCameraCameraManController_GroundHeightAt", 0x35cf80, 32, 0x2712a300,
     reinterpret_cast<void *>(&A::GroundHeightAt)},
    {"nTSSG_cCameraCameraManController_GroundHeightAround", 0x35d260, 32, 0xae5ad81c,
     reinterpret_cast<void *>(&A::GroundHeightAround)},
    {"nTSSG_cCameraCameraManController_PickUnderEye", 0x35d790, 32, 0x5214f112,
     reinterpret_cast<void *>(&A::PickUnderEye)},
    {"nTSSG_cCameraCameraManController_TakePoseFrom", 0x35df00, 32, 0x99d8433b,
     reinterpret_cast<void *>(&A::TakePoseFrom)},
    {"nTSSG_cCameraCameraManController_Drive", 0x35e330, 32, 0x411af444, reinterpret_cast<void *>(&A::Drive)},
    // The message face.
    {"nTSSG_cCameraCameraManController_DoMessage", 0x35cde0, 32, 0xbc373e13,
     reinterpret_cast<void *>(&A::DoMessage2)},
    // The generic face.
    {"nTSSG_cCameraCameraManController_Init", 0x35d710, 32, 0xf48cd5a9, reinterpret_cast<void *>(&A::Init)},
    {"nTSSG_cCameraCameraManController_CopyParams", 0x35ddb0, 32, 0xfc671809,
     reinterpret_cast<void *>(&A::CopyParams)},
    {"nTSSG_cCameraCameraManController_EnableMessages", 0x35db60, 32, 0x8d8d483a,
     reinterpret_cast<void *>(&A::EnableMessages)},
    {"nTSSG_cCameraCameraManController_Reset", 0x35d9e0, 32, 0x3daf4684, reinterpret_cast<void *>(&A::Reset)},
    {"nTSSG_cCameraCameraManController_Update", 0x35e140, 32, 0x0aa6365d, reinterpret_cast<void *>(&A::Update)},
};

} // namespace

REGISTER_HOOKS(kHooks);
