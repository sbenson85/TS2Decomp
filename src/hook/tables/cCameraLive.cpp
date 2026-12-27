#include "hook/hooks.h"
#include "sg/cCameraLive.h"

namespace {

using A = cCameraLiveAdapters;
using Self = nTSSG::cCameraLive;

// nTSSG::cCameraLive (lane 261124o): the live-mode camera. The factory (also stored by src/rz/COMDirectorData.cpp as the
// class's factory RVA), the constructor and the bodies (each reached through the class's vtables and the vtordisp thunks,
// which deliver the static `this` the adapter takes, src/sg/cCameraLive.h). OnQuery 0x358bb0, DoMessage 0x358870 and
// Init 0x3592d0 are the jmp targets of the thunks Ghidra merged them with (db/missed-functions.jsonl). Not hooked: the
// thunks. Two bodies serve other classes too, each hooked after the single-family audit (docs/verification.md; every
// reference from the camera family's own tables and thunks, all ours): QueryInterface 0x359490 (the live and
// neighbourhood message target tables and their vtordisp thunks) and RegisterBindings 0x358a50 (reached only through
// shared_vf_358a46, in the live, build and neighbourhood generic tables).
const HookSpec kHooks[] = {
    {"nTSSG_cCameraLive_Constructor", 0x3582a0, 32, 0xf033d898, const_cast<void *>(CameraLiveConstructor())},
    {"nTSSG_cCameraLive_DeletingDestructor", 0x358520, 32, 0xc27bf07b, reinterpret_cast<void *>(&A::Delete)},
    {"nTSSG_cCameraLive_Create", 0x358b00, 32, 0x71b9e702, reinterpret_cast<void *>(&Self::Create)},
    // Own slots (+0) and the floor sampler.
    {"nTSSG_cCameraLive_SetTargetPoint", 0x359ac0, 32, 0xfaea381f, reinterpret_cast<void *>(&A::SetTargetPoint)},
    {"nTSSG_cCameraLive_CaptureBookmark", 0x3595e0, 32, 0x1b383fde, reinterpret_cast<void *>(&A::CaptureBookmark)},
    {"nTSSG_cCameraLive_RestoreBookmark", 0x359590, 32, 0xd6b2801e, reinterpret_cast<void *>(&A::RestoreBookmark)},
    {"nTSSG_cCameraLive_OwnSlot12", 0x3585c0, 32, 0x90516b9c, reinterpret_cast<void *>(&A::UnidentifiedSlot12)},
    {"nTSSG_cCameraLive_SampleFloorHeight", 0x358c60, 32, 0xf4875260, reinterpret_cast<void *>(&A::SampleFloorHeight)},
    // The behaviour face and the message face.
    {"nTSSG_cCameraLive_OnQuery", 0x358bb0, 32, 0x7d85c842, reinterpret_cast<void *>(&A::OnQuery)},
    {"nTSSG_cCameraLive_DoMessage", 0x358870, 32, 0x1b33f023, reinterpret_cast<void *>(&A::DoMessage2)},
    // The generic face.
    {"nTSSG_cCameraLive_Init", 0x3592d0, 32, 0x606e4769, reinterpret_cast<void *>(&A::Init)},
    {"nTSSG_cCameraLive_Shutdown", 0x359fb0, 32, 0x503156dc, reinterpret_cast<void *>(&A::Shutdown)},
    {"nTSSG_cCameraLive_CopyParams", 0x359cb0, 32, 0x7df52885, reinterpret_cast<void *>(&A::CopyParams)},
    {"nTSSG_cCameraLive_EnableMessages", 0x359660, 32, 0xe60888ef, reinterpret_cast<void *>(&A::EnableMessages)},
    {"nTSSG_cCameraLive_Reset", 0x359520, 32, 0xa1ae28d0, reinterpret_cast<void *>(&A::Reset)},
    {"nTSSG_cCameraLive_PlaceOnScene", 0x359370, 32, 0xec661009, reinterpret_cast<void *>(&A::PlaceOnScene)},
    {"nTSSG_cCameraLive_Update", 0x35a030, 32, 0x1a732325, reinterpret_cast<void *>(&A::Update)},
    // Shared with the build and neighbourhood cameras.
    {"nTSSG_cCameraLive_QueryInterface", 0x359490, 32, 0xd1a31087, reinterpret_cast<void *>(&A::QueryInterface)},
    {"nTSSG_cCameraLive_RegisterBindings", 0x358a50, 32, 0x1a635a4e, reinterpret_cast<void *>(&A::RegisterBindings)},
};

} // namespace

REGISTER_HOOKS(kHooks);
