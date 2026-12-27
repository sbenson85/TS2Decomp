#include "hook/hooks.h"
#include "sg/cIKChain.h"
#include "sg/cIKChainConstProxy.h"
#include "sg/cIKTarget.h"
#include "sg/cIKTargetConstProxy.h"

namespace {

using Chain = nGZSceneDBAnim::cIKChain;
using CA = nGZSceneDBAnim::cIKChainAdapters;
using Target = nGZSceneDBAnim::cIKTarget;
using TA = nGZSceneDBAnim::cIKTargetAdapters;

// cIKTarget's face slots are vtordisp thunks fused with their bodies in one db function each: the thunks stay the
// image's and every hook below is on the body (a manual entry in db/missed-functions.jsonl).
const HookSpec kHooks[] = {
    // The two const proxies (real C++ since lane 261215x): the constructors store our vtables, so the image's slot
    // bodies are reached by no object (in_effect "callers", trapped).
    {"nGZSceneDBAnim_cIKChainConstProxy_Construct", 0xa33020, 9, 0xdc8fa2b9, const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cIKChainConstProxy_Constructor)},
    // cIKChain's face slots are vtordisp thunks; most are fused with their bodies in one db function (manual entries in
    // db/missed-functions.jsonl). The thunks stay the image's; every hook below is on the body.
    {"nGZSceneDBAnim_cIKChain_Construct", 0x9e7550, 32, 0x0a840df7, const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cIKChain_Constructor)},
    {"nGZSceneDBAnim_cIKChain_Destruct", 0x9e77e0, 32, 0x8646eeef, reinterpret_cast<void *>(&CA::Destruct)},
    {"nGZSceneDBAnim_cIKChain_DeletingDestructor", 0x9e7bd0, 32, 0xf9187c34, reinterpret_cast<void *>(&CA::DeletingDestructor)},
    {"nGZSceneDBAnim_cIKChain_Create", 0x9e7de0, 32, 0x18031774, reinterpret_cast<void *>(&Chain::Create)},
    {"nGZSceneDBAnim_cIKChain_QueryInterface", 0x9e7f70, 32, 0x3556e32f, reinterpret_cast<void *>(&CA::QueryInterface)},
    {"nGZSceneDBAnim_cIKChain_AddRef", 0x9e7cc0, 14, 0xc6055253, reinterpret_cast<void *>(&CA::AddRef)},
    {"nGZSceneDBAnim_cIKChain_Release", 0x9e82c0, 32, 0x1eb5b194, reinterpret_cast<void *>(&CA::Release)},
    {"nGZSceneDBAnim_cIKChain_Read", 0x9e7fe0, 32, 0x8d201122, reinterpret_cast<void *>(&CA::Read)},
    {"nGZSceneDBAnim_cIKChain_GetTypeInfo", 0x9e8880, 32, 0x5e9d2e5d, reinterpret_cast<void *>(&CA::GetTypeInfo)},
    {"nGZSceneDBAnim_cIKChain_Write", 0x9e8a50, 32, 0x81adf82a, reinterpret_cast<void *>(&CA::Write)},
    {"nGZSceneDBAnim_cIKChain_OwnerSlot6", 0x9e83c0, 18, 0x3be39167, reinterpret_cast<void *>(&CA::GetOwnerInfo)},
    {"nGZSceneDBAnim_cIKChain_SetOwner", 0x9e83e0, 13, 0x9b6ed296, reinterpret_cast<void *>(&CA::SetOwner)},
    {"nGZSceneDBAnim_cIKChain_SetName", 0x9e8620, 32, 0xf63634cd, reinterpret_cast<void *>(&CA::SetName)},
    {"nGZSceneDBAnim_cIKChain_SetName3", 0x9e8460, 32, 0x6d1abdc6, reinterpret_cast<void *>(&CA::SetName3)},
    {"nGZSceneDBAnim_cIKChain_SetName5", 0x9e8530, 32, 0x4b5d0781, reinterpret_cast<void *>(&CA::SetName5)},
    {"nGZSceneDBAnim_cIKChain_SetName7", 0x9e87f0, 32, 0x117cbbb0, reinterpret_cast<void *>(&CA::SetName7)},
    {"nGZSceneDBAnim_cIKChain_SetName8", 0x9e86f0, 32, 0xccc611c1, reinterpret_cast<void *>(&CA::SetName8)},
    {"nGZSceneDBAnim_cIKChain_SetName9", 0x9e85f0, 32, 0x04dd892c, reinterpret_cast<void *>(&CA::SetName9)},
    {"nGZSceneDBAnim_cIKChain_SetNameCrc", 0x9e8690, 26, 0x40bb55ed, reinterpret_cast<void *>(&CA::SetNameCrc)},
    {"nGZSceneDBAnim_cIKChain_SetSwappedNameCrc", 0x9e86c0, 26, 0xe0683f08, reinterpret_cast<void *>(&CA::SetSwappedNameCrc)},
    {"nGZSceneDBAnim_cIKChain_SetName3Crc", 0x9e8400, 26, 0x8026e6ab, reinterpret_cast<void *>(&CA::SetName3Crc)},
    {"nGZSceneDBAnim_cIKChain_SetName5Crc", 0x9e84d0, 26, 0xe0881fe3, reinterpret_cast<void *>(&CA::SetName5Crc)},
    {"nGZSceneDBAnim_cIKChain_SetSwappedName3Crc", 0x9e8430, 26, 0x80c6c640, reinterpret_cast<void *>(&CA::SetSwappedName3Crc)},
    {"nGZSceneDBAnim_cIKChain_SetSwappedName5Crc", 0x9e8500, 26, 0x0eb69e5f, reinterpret_cast<void *>(&CA::SetSwappedName5Crc)},
    {"nGZSceneDBAnim_cIKChain_SetRef", 0x9e85a0, 32, 0xe4b4c050, reinterpret_cast<void *>(&CA::SetRef)},
    {"nGZSceneDBAnim_cIKChain_AddTarget", 0x9e7c00, 32, 0xad2ccd30, reinterpret_cast<void *>(&CA::AddTarget)},
    {"nGZSceneDBAnim_cIKChain_RemoveAt", 0x9e82f0, 32, 0x8a9b379b, reinterpret_cast<void *>(&CA::RemoveTargetAt)},
    {"nGZSceneDBAnim_cIKChain_TargetAt", 0x9e7e70, 13, 0xc8ca608f, reinterpret_cast<void *>(&CA::GetTargetAt)},
    // Slot 25's body (thunk 0x9e7cce) is not hooked: its bytes are folded with shared_vf_2b642e (db/families.jsonl).
    {"nGZSceneDBAnim_cIKChain_Name", 0x9e7f10, 15, 0x0f2b6382, reinterpret_cast<void *>(&CA::GetName)},
    {"nGZSceneDBAnim_cIKChain_SwappedName", 0x9e7f30, 15, 0x8a6ef539, reinterpret_cast<void *>(&CA::GetSwappedName)},
    {"nGZSceneDBAnim_cIKChain_Name3", 0x9e7cf0, 15, 0xf6ad8750, reinterpret_cast<void *>(&CA::GetName3)},
    {"nGZSceneDBAnim_cIKChain_SwappedName3", 0x9e7d10, 15, 0x0b6d41c4, reinterpret_cast<void *>(&CA::GetSwappedName3)},
    {"nGZSceneDBAnim_cIKChain_Name5", 0x9e7db0, 15, 0x77ae33ad, reinterpret_cast<void *>(&CA::GetName5)},
    {"nGZSceneDBAnim_cIKChain_SwappedName5", 0x9e7dd0, 15, 0xf2eba516, reinterpret_cast<void *>(&CA::GetSwappedName5)},
    {"nGZSceneDBAnim_cIKChain_Name7", 0x9e8860, 15, 0x8e28d77f, reinterpret_cast<void *>(&CA::GetName7)},
    {"nGZSceneDBAnim_cIKChain_Name8", 0x9e8830, 9, 0xf9c45e24, reinterpret_cast<void *>(&CA::GetName8)},
    {"nGZSceneDBAnim_cIKChain_Name9", 0x9e7ea0, 9, 0x964bc886, reinterpret_cast<void *>(&CA::GetName9)},
    {"nGZSceneDBAnim_cIKChain_Ref", 0x9e7e60, 7, 0x0e5ea45c, reinterpret_cast<void *>(&CA::GetRef)},
    {"nGZSceneDBAnim_cIKChain_IndexOf", 0x9e7ec0, 32, 0xc36885fd, reinterpret_cast<void *>(&CA::IndexOfTarget)},
    {"nGZSceneDBAnim_cIKChain_Count", 0x9e7f50, 10, 0x8c29928a, reinterpret_cast<void *>(&CA::GetTargetCount)},
    {"nGZSceneDBAnim_cIKChain_FindTagged", 0x9e8930, 32, 0x88cc2532, reinterpret_cast<void *>(&CA::FindTagged)},
    {"nGZSceneDBAnim_cIKChain_AnyTargetAccepts", 0x9e89d0, 32, 0x98c1d76c, reinterpret_cast<void *>(&CA::AnyTargetAccepts)},
    {"nGZSceneDBAnim_cIKChain_ContainsValue", 0x9e7d30, 32, 0x33bc3bc1, reinterpret_cast<void *>(&CA::HasFlag)},

    {"nGZSceneDBAnim_cIKTarget_Construct", 0x9e8d30, 32, 0x6e7b5a68, const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cIKTarget_Constructor)},
    {"nGZSceneDBAnim_cIKTarget_Destruct", 0x9e8ed0, 32, 0xf13185e7, reinterpret_cast<void *>(&TA::Destruct)},
    {"nGZSceneDBAnim_cIKTarget_DeletingDestructor", 0x9e9100, 32, 0x56cb5a12, reinterpret_cast<void *>(&TA::DeletingDestructor)},
    {"nGZSceneDBAnim_cIKTarget_Create", 0x9e9180, 32, 0xe5263bd0, reinterpret_cast<void *>(&Target::Create)},
    {"nGZSceneDBAnim_cIKTarget_TypeId", 0x9e91c0, 6, 0x8740f178, reinterpret_cast<void *>(&Target::TypeId)},
    {"nGZSceneDBAnim_cIKTarget_QueryInterface", 0x9e91e0, 32, 0xdffbf216, reinterpret_cast<void *>(&TA::QueryInterface)},
    {"nGZSceneDBAnim_cIKTarget_Read", 0x9e9250, 32, 0x210446b7, reinterpret_cast<void *>(&TA::Read)},
    {"nGZSceneDBAnim_cIKTarget_GetTypeInfo", 0x9e9540, 32, 0xd0551de5, reinterpret_cast<void *>(&TA::GetTypeInfo)},
    {"nGZSceneDBAnim_cIKTarget_Write", 0x9e9670, 32, 0x045a834f, reinterpret_cast<void *>(&TA::Write)},
    {"nGZSceneDBAnim_cIKTarget_OwnerSlot6", 0x9e9350, 18, 0x88df3150, reinterpret_cast<void *>(&TA::GetOwnerInfo)},
    {"nGZSceneDBAnim_cIKTarget_SetOwner", 0x9e9430, 13, 0xb7e724e7, reinterpret_cast<void *>(&TA::SetOwner)},
    {"nGZSceneDBAnim_cIKTarget_SetFlag", 0x9e94c0, 13, 0xd824ebc1, reinterpret_cast<void *>(&TA::SetFlag)},
    {"nGZSceneDBAnim_cIKTarget_SetName", 0x9e9390, 32, 0x41275cd7, reinterpret_cast<void *>(&TA::SetName)},
    {"nGZSceneDBAnim_cIKTarget_SetName3", 0x9e9480, 32, 0xa9da7ccc, reinterpret_cast<void *>(&TA::SetName3)},
    {"nGZSceneDBAnim_cIKTarget_SetName4", 0x9e9450, 32, 0xa46cbf66, reinterpret_cast<void *>(&TA::SetName4)},
    {"nGZSceneDBAnim_cIKTarget_SetName5", 0x9e94e0, 32, 0x934f3340, reinterpret_cast<void *>(&TA::SetName5)},
    {"nGZSceneDBAnim_cIKTarget_SetName6", 0x9e9400, 32, 0x4dce854a, reinterpret_cast<void *>(&TA::SetName6)},
    {"nGZSceneDBAnim_cIKTarget_Owner", 0x9e91d0, 7, 0x965580ec, reinterpret_cast<void *>(&TA::GetOwner)},
    {"nGZSceneDBAnim_cIKTarget_Flag", 0x9e9510, 7, 0xf284d56b, reinterpret_cast<void *>(&TA::GetFlag)},
    {"nGZSceneDBAnim_cIKTarget_Name", 0x9e9130, 15, 0x2ab4e022, reinterpret_cast<void *>(&TA::GetName)},
    {"nGZSceneDBAnim_cIKTarget_SwappedName", 0x9e9150, 15, 0xaff17699, reinterpret_cast<void *>(&TA::GetSwappedName)},
    {"nGZSceneDBAnim_cIKTarget_Name3", 0x9e9370, 15, 0xd33204f0, reinterpret_cast<void *>(&TA::GetName3)},
    {"nGZSceneDBAnim_cIKTarget_Matches", 0x9e95f0, 32, 0xf6dd4726, reinterpret_cast<void *>(&TA::Matches)},
    {"nGZSceneDBAnim_cIKTarget_Accepts", 0x9e9640, 27, 0xf4bb4420, reinterpret_cast<void *>(&TA::Accepts)},

    {"nGZSceneDBAnim_cIKTargetConstProxy_Construct", 0xa32dd0, 9, 0x9b2471d7, const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cIKTargetConstProxy_Constructor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
