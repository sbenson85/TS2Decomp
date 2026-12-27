#include "hook/hooks.h"
#include "sg/cActiveAnimCamera.h"

namespace {

using nGZSceneDBAnim::cActiveAnimCamera;
using nGZSceneDBAnim::cActiveAnimCameraAdapters;

// cActiveAnimCamera (lane 261121e, row AN-6b; a real class since lane 261122i). The constructor is the compiler's (named by
// /alternatename in src/sg/cActiveAnimCamera.cpp); the face bodies run after the image's vtordisp thunks. The face's slot 0
// body 0x9f6f40 is hooked with the Attribute's rows (cActiveAnimAttribute table), as both vtables use it.
const HookSpec kHooks[] = {
    {"cActiveAnimCamera_Construct", 0x9f6a30, 32, 0x541b7218, const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cActiveAnimCamera_Constructor)},
    {"cActiveAnimCamera_Destruct", 0x9f6d70, 32, 0xecb4a362, reinterpret_cast<void *>(&cActiveAnimCameraAdapters::Destruct)},
    {"cActiveAnimCamera_DeletingDestructor", 0x9f6ee0, 32, 0x5390b030,
     reinterpret_cast<void *>(&cActiveAnimCameraAdapters::DeletingDestructor)},
    {"cActiveAnimCamera_Factory", 0x9f6f70, 32, 0x7cd0417e, reinterpret_cast<void *>(&cActiveAnimCamera::Create)},
    {"cActiveAnimCamera_FindOutlet", 0x9f77d0, 32, 0x838d6fa2, reinterpret_cast<void *>(&cActiveAnimCameraAdapters::FindOutlet)},
    {"cActiveAnimCamera_MakeChannel", 0x9f7520, 32, 0xd06d55d0, reinterpret_cast<void *>(&cActiveAnimCameraAdapters::MakeChannel)},
    {"cActiveAnimCameraFace_Update", 0x9f7000, 32, 0x5269bb06, reinterpret_cast<void *>(&cActiveAnimCameraAdapters::Update)},
    {"cActiveAnimCameraUnknown_QueryInterface", 0x9f74a0, 32, 0x6d7e8d03,
     reinterpret_cast<void *>(&cActiveAnimCameraAdapters::QueryInterface)},
};
REGISTER_HOOKS(kHooks);

} // namespace
