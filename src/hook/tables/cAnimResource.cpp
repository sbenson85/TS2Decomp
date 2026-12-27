#include "hook/hooks.h"
#include "sg/cAnimResource.h"

namespace {

// Thunks of the cAnimResource virtual base (vtable 0xe65ec4). Each is 14 bytes: the vtordisp adjustment and a jump
// to a verified cSGResource body. Slots 10 and 13 are not done yet (see src/sg/cAnimResource.h). Then the class's
// own bodies (lane 261120b; real C++ since lane 261122q): life cycle, persistence and the face slot bodies, each
// hooked at its own start (the face's vtordisp thunks before them stay the image's), through the adapters.
using nGZSceneDBAnim::cAnimResource;
using A = nGZSceneDBAnim::cAnimResourceAdapters;

const HookSpec kHooks[] = {
    {"nGZSceneDBAnim_cAnimResource_vf196_6", 0xa10195, 14, 0xfd0e8fad, reinterpret_cast<void *>(&A::VirtualBaseIfObject)},
    {"nGZSceneDBAnim_cAnimResource_vf196_7", 0xa0f3ae, 14, 0xd780b8b9, reinterpret_cast<void *>(&A::GetOwner)},
    {"nGZSceneDBAnim_cAnimResource_vf196_9", 0xa10187, 14, 0x78577f4f, reinterpret_cast<void *>(&A::GetVirtualBase)},
    {"nGZSceneDBAnim_cAnimResource_vf196_11", 0xa0f554, 14, 0x95a321a4, reinterpret_cast<void *>(&A::CompareIdentity)},
    {"nGZSceneDBAnim_cAnimResource_vf196_15", 0xa103ce, 14, 0x421136e1, reinterpret_cast<void *>(&A::SetResource)},
    {"nGZSceneDBAnim_cAnimResource_vf196_16", 0xa101e0, 14, 0x07198e9c, reinterpret_cast<void *>(&A::SetFlag)},
    {"nGZSceneDBAnim_cAnimResource_vf196_22", 0xa101a3, 14, 0x071e10b9, reinterpret_cast<void *>(&A::CopyKeyTo)},
    {"nGZSceneDBAnim_cAnimResource_vf196_23", 0xa0f57b, 14, 0x8256a485, reinterpret_cast<void *>(&A::GetFlag)},
    {"nGZSceneDBAnim_cAnimResource_vf196_24", 0xa0fb19, 14, 0x78f235f0, reinterpret_cast<void *>(&A::ForwardKey)},
    {"FUN_a0a0ee00", 0xa0ee00, 32, 0xfa75f455, const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cAnimResource_Constructor)},
    {"FUN_a0a0efd0", 0xa0efd0, 32, 0x63bb868b, reinterpret_cast<void *>(&A::Destruct)},
    {"nGZSceneDBAnim_cAnimResource_vf12", 0xa0f170, 32, 0x9d0249c0, reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"nGZSceneDBAnim_cAnimResource_QueryInterface", 0xa0f810, 32, 0xa38e24c8, reinterpret_cast<void *>(&A::QueryInterface)},
    {"FUN_a0a0fb40", 0xa0fb40, 32, 0xddcca17c, reinterpret_cast<void *>(&A::RemoveTarget)},
    {"FUN_a0a0f880", 0xa0f880, 32, 0x68372d4d, reinterpret_cast<void *>(&A::Read)},
    {"FUN_a0a105f0", 0xa105f0, 32, 0x79540e44, reinterpret_cast<void *>(&A::GetTypeInfo)},
    {"FUN_a0a106c0", 0xa106c0, 32, 0x81adf82a, reinterpret_cast<void *>(&A::Write)},
    {"nGZSceneDBAnim_cAnimResource_vf204_35_body", 0xa0f4d0, 31, 0x7391d8e0, reinterpret_cast<void *>(&A::GetProperty)},
    {"nGZSceneDBAnim_cAnimResource_vf204_57_body", 0xa0f570, 11, 0x22604c9b, reinterpret_cast<void *>(&A::HasFlagBits0To1)},
    {"nGZSceneDBAnim_cAnimResource_vf204_52_body", 0xa0f790, 32, 0x838bee7e, reinterpret_cast<void *>(&A::CountValidTargets)},
    {"nGZSceneDBAnim_cAnimResource_vf204_2_body", 0xa10290, 25, 0x8efa4e16, reinterpret_cast<void *>(&A::SetEventProperty)},
    {"nGZSceneDBAnim_cAnimResource_vf204_31_body", 0xa102c0, 32, 0x5a341302, reinterpret_cast<void *>(&A::SetFlagBits)},
    {"nGZSceneDBAnim_cAnimResource_vf204_5_body", 0xa10300, 10, 0x85cf5582, reinterpret_cast<void *>(&A::SetKind)},
    {"nGZSceneDBAnim_cAnimResource_vf204_27_body", 0xa10330, 10, 0x1754ad31, reinterpret_cast<void *>(&A::SetHeaderFlagBit1)},
    {"nGZSceneDBAnim_cAnimResource_vf204_30_body", 0xa103a0, 13, 0xafc0d0df, reinterpret_cast<void *>(&A::SetPreviousLink)},
    {"nGZSceneDBAnim_cAnimResource_vf204_1_body", 0xa10410, 32, 0x1d8429c9, reinterpret_cast<void *>(&A::SetEventText)},
    {"nGZSceneDBAnim_cAnimResource_vf204_11_body", 0xa10440, 14, 0x68c35d8d, reinterpret_cast<void *>(&A::SetTurnAngle)},
    {"nGZSceneDBAnim_cAnimResource_vf204_33_body", 0xa105a0, 15, 0x341d7061, reinterpret_cast<void *>(&A::NameText)},
    {"FUN_a0a0f440", 0xa0f440, 32, 0x75d3ed46, reinterpret_cast<void *>(&cAnimResource::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
