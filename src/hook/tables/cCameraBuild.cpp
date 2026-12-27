#include "hook/hooks.h"
#include "sg/cCameraBuild.h"

namespace {

using A = cCameraBuildAdapters;
using Self = nTSSG::cCameraBuild;

// nTSSG::cCameraBuild (lane 261124o): the build and buy modes' camera. The factory (also stored by
// src/rz/COMDirectorData.cpp as the class's factory RVA), the constructor and the bodies (each reached through the
// class's vtables and the vtordisp thunks, which deliver the static `this` the adapter takes, src/sg/cCameraBuild.h).
// Not hooked here: the thunks; the deleting destructor 0x35a340 (the Sims 1 controller's, hooked there); RegisterBindings
// 0x358a50 (the live camera's body, shared: hooked in src/hook/tables/cCameraLive.cpp).
const HookSpec kHooks[] = {
    {"nTSSG_cCameraBuild_Constructor", 0x35a1b0, 32, 0x31705927, const_cast<void *>(CameraBuildConstructor())},
    {"nTSSG_cCameraBuild_Create", 0x35a510, 32, 0x7a99ecc0, reinterpret_cast<void *>(&Self::Create)},
    // Own slot 3 (+0).
    {"nTSSG_cCameraBuild_SetTargetPoint", 0x35a850, 32, 0xfaea381f, reinterpret_cast<void *>(&A::SetTargetPoint)},
    // The message face.
    {"nTSSG_cCameraBuild_DoMessage", 0x35a420, 32, 0x43364747, reinterpret_cast<void *>(&A::DoMessage2)},
    // The generic face.
    {"nTSSG_cCameraBuild_Init", 0x35a600, 32, 0xc97c4b8c, reinterpret_cast<void *>(&A::Init)},
    {"nTSSG_cCameraBuild_EnableMessages", 0x35a6f0, 32, 0xd50c5899, reinterpret_cast<void *>(&A::EnableMessages)},
};

} // namespace

REGISTER_HOOKS(kHooks);
