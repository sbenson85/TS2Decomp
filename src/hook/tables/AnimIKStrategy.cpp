#include "hook/hooks.h"
#include "sg/cIKStrategy.h"

namespace {

using nGZSceneDBAnim::cIKStrategy7DOF;
using nGZSceneDBAnim::cIKStrategy7DOFAdapters;
using nGZSceneDBAnim::cIKStrategyLookAt;
using nGZSceneDBAnim::cIKStrategyLookAtAdapters;
using nGZSceneDBAnim::cIKStrategyLookAtDog;
using nGZSceneDBAnim::cIKStrategyLookAtDogAdapters;

// The IK strategies (lane 261123f, row AN-IKSTRAT), real C++ inheritance: the face bodies behind their vtordisp thunks
// (the thunks stay the image's), each through its adapter; the constructor ours by its C name. The folded AddRef,
// Release and Read bodies are not hooked (src/sg/cIKStrategy.h).
const HookSpec kHooks[] = {
    {"cIKStrategy7DOF_Construct", 0x9e97e0, 32, 0xa158b798, const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cIKStrategy7DOF_Constructor)},
    {"cIKStrategy7DOF_Destruct", 0x9e9880, 32, 0x7b6aa250, reinterpret_cast<void *>(&cIKStrategy7DOFAdapters::Destruct)},
    {"cIKStrategy7DOF_DeletingDestructor", 0x9e98c0, 32, 0x98a09038, reinterpret_cast<void *>(&cIKStrategy7DOFAdapters::DeletingDestructor)},
    {"cIKStrategy7DOF_Create", 0x9ea7f0, 32, 0xeff6bd73, reinterpret_cast<void *>(&cIKStrategy7DOF::Create)},
    {"cIKStrategy7DOF_ClassId", 0x9ea830, 6, 0xbffbaa17, reinterpret_cast<void *>(&cIKStrategy7DOF::ClassId)},
    {"cIKStrategy7DOF_QueryInterface", 0x9ea840, 32, 0x09abfc61, reinterpret_cast<void *>(&cIKStrategy7DOFAdapters::QueryInterface)},
    {"cIKStrategy7DOF_GetTypeInfo", 0x9ea9e0, 32, 0xbcf382ea, reinterpret_cast<void *>(&cIKStrategy7DOFAdapters::GetTypeInfo)},
    {"cIKStrategy7DOF_Write", 0x9eaaa0, 32, 0x79c6bdcc, reinterpret_cast<void *>(&cIKStrategy7DOFAdapters::Write)},
    {"cIKStrategy7DOF_Solve", 0x9e9cb0, 32, 0x71e3771b, reinterpret_cast<void *>(&cIKStrategy7DOFAdapters::Solve)},
    {"cIKStrategy7DOF_AlignEnd", 0x9e98f0, 32, 0x649cdc2b, reinterpret_cast<void *>(&cIKStrategy7DOFAdapters::AlignEnd)},
    {"cIKStrategy7DOF_SetupJoints", 0x9ea8d0, 32, 0x14993681, reinterpret_cast<void *>(&cIKStrategy7DOFAdapters::SetupJoints)},
    // cIKStrategyLookAt: ClassId (folded with cActiveAnimLookAt's slot 23) and SetupJoints (shared_vf_9eb55d, with
    // cIKStrategyLookAtDog) stay the image's.
    {"cIKStrategyLookAt_Construct", 0x9eab00, 32, 0x631d7f27, const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cIKStrategyLookAt_Constructor)},
    {"cIKStrategyLookAt_Destruct", 0x9eaba0, 32, 0x863bce5e, reinterpret_cast<void *>(&cIKStrategyLookAtAdapters::Destruct)},
    {"cIKStrategyLookAt_DeletingDestructor", 0x9eabe0, 32, 0xf6e295ed, reinterpret_cast<void *>(&cIKStrategyLookAtAdapters::DeletingDestructor)},
    {"cIKStrategyLookAt_Create", 0x9eb490, 32, 0x16412a10, reinterpret_cast<void *>(&cIKStrategyLookAt::Create)},
    {"cIKStrategyLookAt_QueryInterface", 0x9eb4e0, 32, 0x09abfc61, reinterpret_cast<void *>(&cIKStrategyLookAtAdapters::QueryInterface)},
    {"cIKStrategyLookAt_GetTypeInfo", 0x9eb650, 32, 0xd1d127d2, reinterpret_cast<void *>(&cIKStrategyLookAtAdapters::GetTypeInfo)},
    {"cIKStrategyLookAt_Write", 0x9eb720, 32, 0x79c6bdcc, reinterpret_cast<void *>(&cIKStrategyLookAtAdapters::Write)},
    {"cIKStrategyLookAt_Solve", 0x9eade0, 32, 0x4c3be2cc, reinterpret_cast<void *>(&cIKStrategyLookAtAdapters::Solve)},
    {"cIKStrategyLookAt_AlignEnd", 0x9eac10, 32, 0x83bf4d65, reinterpret_cast<void *>(&cIKStrategyLookAtAdapters::AlignEnd)},
    // cIKStrategyLookAtDog (lane 261128a): ClassId (folded with cActiveAnimLookAtDog's slot 23) and SetupJoints
    // (shared_vf_9eb55d, with cIKStrategyLookAt) stay the image's.
    {"cIKStrategyLookAtDog_Construct", 0x9eb780, 32, 0x77cbde30, const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cIKStrategyLookAtDog_Constructor)},
    {"cIKStrategyLookAtDog_Destruct", 0x9eb820, 32, 0xf92e2496, reinterpret_cast<void *>(&cIKStrategyLookAtDogAdapters::Destruct)},
    {"cIKStrategyLookAtDog_DeletingDestructor", 0x9eb860, 32, 0x2e08b489, reinterpret_cast<void *>(&cIKStrategyLookAtDogAdapters::DeletingDestructor)},
    {"cIKStrategyLookAtDog_Create", 0x9ec170, 32, 0x1b6cd7ee, reinterpret_cast<void *>(&cIKStrategyLookAtDog::Create)},
    {"cIKStrategyLookAtDog_QueryInterface", 0x9ec1c0, 32, 0x7bc5b1b4, reinterpret_cast<void *>(&cIKStrategyLookAtDogAdapters::QueryInterface)},
    {"cIKStrategyLookAtDog_GetTypeInfo", 0x9ec250, 32, 0xd1d127d2, reinterpret_cast<void *>(&cIKStrategyLookAtDogAdapters::GetTypeInfo)},
    {"cIKStrategyLookAtDog_Write", 0x9ec320, 32, 0x79c6bdcc, reinterpret_cast<void *>(&cIKStrategyLookAtDogAdapters::Write)},
    {"cIKStrategyLookAtDog_Solve", 0x9eba60, 32, 0x7755c204, reinterpret_cast<void *>(&cIKStrategyLookAtDogAdapters::Solve)},
    {"cIKStrategyLookAtDog_AlignEnd", 0x9eb890, 32, 0x83bf4d65, reinterpret_cast<void *>(&cIKStrategyLookAtDogAdapters::AlignEnd)},
};
REGISTER_HOOKS(kHooks);

} // namespace
