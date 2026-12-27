#include "hook/hooks.h"
#include "sg/cCameraNeighborhood.h"

namespace {

using A = cCameraNeighborhoodAdapters;
using Self = nTSSG::cCameraNeighborhood;

// nTSSG::cCameraNeighborhood (lane 261124o): the neighbourhood view's camera. The factory (also stored by
// src/rz/COMDirectorData.cpp as the class's factory RVA), the constructor, the deleting destructor and the bodies (each
// reached through the class's vtables and the vtordisp thunks, which deliver the static `this` the adapter takes,
// src/sg/cCameraNeighborhood.h). Not hooked: the thunks; the destructor 0x35acf0 (only 0x35ade0 calls it: in effect
// through it, trapped); QueryInterface 0x359490 and RegisterBindings 0x358a50 (the live camera's bodies, shared: hooked
// in src/hook/tables/cCameraLive.cpp).
const HookSpec kHooks[] = {
    {"nTSSG_cCameraNeighborhood_Constructor", 0x35ab10, 32, 0xecaa97f0, const_cast<void *>(CameraNeighborhoodConstructor())},
    {"nTSSG_cCameraNeighborhood_DeletingDestructor", 0x35ade0, 32, 0xa0f2cbab, reinterpret_cast<void *>(&A::Delete)},
    {"nTSSG_cCameraNeighborhood_Create", 0x35b350, 32, 0xd3553cc3, reinterpret_cast<void *>(&Self::Create)},
    // Own slots (+0).
    {"nTSSG_cCameraNeighborhood_SetTargetPoint", 0x35b8c0, 32, 0x6384ff29, reinterpret_cast<void *>(&A::SetTargetPoint)},
    {"nTSSG_cCameraNeighborhood_StepPointByVelocity", 0x35bb80, 32, 0xc150b470, reinterpret_cast<void *>(&A::StepPointByVelocity)},
    {"nTSSG_cCameraNeighborhood_ClampToZoomRange", 0x35ae70, 32, 0x2827fd65, reinterpret_cast<void *>(&A::ClampToZoomRange)},
    {"nTSSG_cCameraNeighborhood_OwnSlot11", 0x35af50, 32, 0x78a66110, reinterpret_cast<void *>(&A::UnidentifiedSlot11)},
    {"nTSSG_cCameraNeighborhood_IsBelowClearance", 0x35b510, 32, 0x123749e3, reinterpret_cast<void *>(&A::IsBelowClearance)},
    // The behaviour face and the message face.
    {"nTSSG_cCameraNeighborhood_OnQuery", 0x35b400, 32, 0xba81084e, reinterpret_cast<void *>(&A::OnQuery)},
    {"nTSSG_cCameraNeighborhood_DoMessage", 0x35b080, 32, 0x96483839, reinterpret_cast<void *>(&A::DoMessage2)},
    // The generic face.
    {"nTSSG_cCameraNeighborhood_Init", 0x35b4b0, 32, 0x63cabe35, reinterpret_cast<void *>(&A::Init)},
    {"nTSSG_cCameraNeighborhood_Shutdown", 0x35bb00, 32, 0x2569fc90, reinterpret_cast<void *>(&A::Shutdown)},
    {"nTSSG_cCameraNeighborhood_EnableMessages", 0x35b870, 32, 0x2d87e14f, reinterpret_cast<void *>(&A::EnableMessages)},
};

} // namespace

REGISTER_HOOKS(kHooks);
