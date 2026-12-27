#include "hook/hooks.h"
#include "sg/cActiveAnimSkeletal.h"

namespace {

using nGZSceneDBAnim::cActiveAnimSkeletal;
using nGZSceneDBAnim::cActiveAnimSkeletalAdapters;

// The face and unknown bodies run after their vtordisp thunks (the image's, `sub ecx, [ecx - 4]; jmp body`); only
// this class's thunks reach them (0x9f7df0 from 0x9f7ddc, 0x9f7eb0 from 0x9f7ea1, 0x9f8580 from 0x9f856e). The image's
// IK and LookAt constructors and destructors call 0x9f7ab0 (the flag 0) and 0x9f7cb0 on their objects.
const HookSpec kHooks[] = {
    {"cActiveAnimSkeletal_Construct", 0x9f7ab0, 32, 0xda620d6f,
     const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cActiveAnimSkeletal_Constructor)},
    {"cActiveAnimSkeletal_Destruct", 0x9f7cb0, 32, 0x56289554, reinterpret_cast<void *>(&cActiveAnimSkeletalAdapters::Destruct)},
    {"cActiveAnimSkeletal_DeletingDestructor", 0x9f7d90, 32, 0xdd8127f6,
     reinterpret_cast<void *>(&cActiveAnimSkeletalAdapters::DeletingDestructor)},
    {"cActiveAnimSkeletal_Create", 0x9f7e20, 32, 0x90c15af0, reinterpret_cast<void *>(&cActiveAnimSkeletal::Create)},
    {"cActiveAnimSkeletal_UpdateRequest", 0x9f7df0, 21, 0xe50c2872,
     reinterpret_cast<void *>(&cActiveAnimSkeletalAdapters::Advance)},
    {"cActiveAnimSkeletal_Update", 0x9f7eb0, 32, 0xe06dbb87, reinterpret_cast<void *>(&cActiveAnimSkeletalAdapters::Update)},
    {"cActiveAnimSkeletal_QueryInterface", 0x9f8580, 32, 0x247aa722,
     reinterpret_cast<void *>(&cActiveAnimSkeletalAdapters::QueryInterface)},
    // Primary slot 9 (lane 261121i); its body serves the slot in this class's family's vtables only.
    {"cActiveAnimSkeletal_Step", 0x9f8610, 32, 0xee37aaac, reinterpret_cast<void *>(&cActiveAnimSkeletalAdapters::Step)},
};
REGISTER_HOOKS(kHooks);

} // namespace
