#include "hook/hooks.h"
#include "sg/cChoreoHandler.h"

namespace {

using nGZSceneDBAnim::cChoreoHandlerAdapters;

// cChoreoHandler (lane 261124n, row CH-2). The constructor is the compiler's (named by /alternatename in
// src/sg/cChoreoHandler.cpp); the face bodies run after the image's vtordisp thunks, so each row takes the adapter that
// finds the object from the face. The shared bodies (SetOwner 0xa232a0, At 0xa23de0, Owner 0x2629a0, Tick 0x2b6360,
// Count 0x2bbcb0, SetTick 0x1eeb80) are folded across unrelated classes and stay unhooked.
const HookSpec kHooks[] = {
    {"cChoreoHandler_Construct", 0xa333b0, 32, 0x29eea280, const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cChoreoHandler_Constructor)},
    {"cChoreoHandler_Destruct", 0xa33440, 32, 0xd801a81c, reinterpret_cast<void *>(&cChoreoHandlerAdapters::Destruct)},
    {"cChoreoHandler_DeletingDestructor", 0xa334c0, 32, 0x91c55546,
     reinterpret_cast<void *>(&cChoreoHandlerAdapters::DeletingDestructor)},
    {"cChoreoHandlerUnknown_QueryInterface", 0xa33980, 32, 0x1979f4e2,
     reinterpret_cast<void *>(&cChoreoHandlerAdapters::QueryInterface)},
    {"cChoreoHandlerUnknown_AddRef", 0xa33640, 8, 0x85143c78, reinterpret_cast<void *>(&cChoreoHandlerAdapters::AddRef)},
    {"cChoreoHandlerUnknown_Release", 0xa339e0, 25, 0x550fb5f3, reinterpret_cast<void *>(&cChoreoHandlerAdapters::Release)},
    {"cChoreoHandlerFace_Update", 0xa33650, 32, 0xe9915025, reinterpret_cast<void *>(&cChoreoHandlerAdapters::Update)},
    {"cChoreoHandlerFace_ShiftTimes", 0xa33b90, 32, 0xe2501486, reinterpret_cast<void *>(&cChoreoHandlerAdapters::ShiftTimes)},
    {"cChoreoHandlerFace_FindByOwner", 0xa334e0, 32, 0xd1101832,
     reinterpret_cast<void *>(&cChoreoHandlerAdapters::FindByOwner)},
    {"cChoreoHandlerFace_Insert", 0xa33540, 32, 0xee30e6c8, reinterpret_cast<void *>(&cChoreoHandlerAdapters::Insert)},
    {"cChoreoHandlerFace_RemoveAt", 0xa33a00, 32, 0x6b27b167, reinterpret_cast<void *>(&cChoreoHandlerAdapters::RemoveAt)},
    {"cChoreoHandlerFace_RemoveAll", 0xa33b50, 32, 0x6ceeb9a7, reinterpret_cast<void *>(&cChoreoHandlerAdapters::RemoveAll)},
    {"cChoreoHandlerFace_Handle", 0xa33870, 32, 0x0879b437, reinterpret_cast<void *>(&cChoreoHandlerAdapters::Handle)},
    {"cChoreoHandlerFace_FindInterface", 0xa33910, 32, 0x05df3be3,
     reinterpret_cast<void *>(&cChoreoHandlerAdapters::FindInterface)},
    {"cChoreoHandlerFace_IndexOf", 0xa338e0, 32, 0xaff3a1dd, reinterpret_cast<void *>(&cChoreoHandlerAdapters::IndexOf)},
};
REGISTER_HOOKS(kHooks);

} // namespace
