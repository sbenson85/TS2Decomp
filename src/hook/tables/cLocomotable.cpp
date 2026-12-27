#include "hook/hooks.h"
#include "sg/cLocomotable.h"

namespace {

// Thunked slots of the nTSSG::cLocomotable secondary subobjects (vtables at +860 and +872). Each is 14 bytes: the
// vtordisp adjustment and a jump to a field getter, reproduced in src/sg/cLocomotable.cpp.
using nTSSG::cLocomotableSubobject;
using Adapters = nTSSG::cLocomotableClassAdapters;

const HookSpec kHooks[] = {
    {"nTSSG_cLocomotable_vf860_55", 0x280d35, 14, 0xd2cbd48e, MemberAddress(&cLocomotableSubobject::Vf860_55)},
    {"nTSSG_cLocomotable_vf872_25", 0x28270c, 14, 0x909c421f, MemberAddress(&cLocomotableSubobject::Vf872_25)},
    {"nTSSG_cLocomotable_vf872_24", 0x282a1c, 14, 0x965780f4, MemberAddress(&cLocomotableSubobject::Vf872_24)},
    {"nTSSG_cLocomotable_vf860_20", 0x2837ec, 14, 0xd8b554ad, MemberAddress(&cLocomotableSubobject::Vf860_20)},
    {"nTSSG_cLocomotable_vf860_126", 0x2837fa, 14, 0x1544421c, MemberAddress(&cLocomotableSubobject::Vf860_126)},
    {"nTSSG_cLocomotable_vf872_26", 0x283808, 14, 0xac91947c, MemberAddress(&cLocomotableSubobject::Vf872_26)},
    {"nTSSG_cLocomotable_vf860_39", 0x2839d3, 14, 0xd2329f16, MemberAddress(&cLocomotableSubobject::Vf860_39)},
    {"nTSSG_cLocomotable_vf860_134", 0x28651d, 14, 0x341ecd7c, MemberAddress(&cLocomotableSubobject::Vf860_134)},
    {"nTSSG_cLocomotable_vf860_49", 0x286fd9, 14, 0x5571d08a, MemberAddress(&cLocomotableSubobject::Vf860_49)},
    {"nTSSG_cLocomotable_vf860_37", 0x286fe7, 14, 0xaf614f9e, MemberAddress(&cLocomotableSubobject::Vf860_37)},
    {"nTSSG_cLocomotable_vf860_33", 0x2874e8, 14, 0x45fb236d, MemberAddress(&cLocomotableSubobject::Vf860_33)},
    {"nTSSG_cLocomotable_vf860_68", 0x2874f6, 14, 0x6799d46d, MemberAddress(&cLocomotableSubobject::Vf860_68)},
    {"nTSSG_cLocomotable_vf860_76", 0x287504, 14, 0x4bf60a41, MemberAddress(&cLocomotableSubobject::Vf860_76)},
    {"nTSSG_cLocomotable_vf860_35", 0x287683, 14, 0x94202259, MemberAddress(&cLocomotableSubobject::Vf860_35)},
    {"nTSSG_cLocomotable_vf872_27", 0x287691, 14, 0xe99eb224, MemberAddress(&cLocomotableSubobject::Vf872_27)},

    // The class (lane 261127y): construction and destruction, then the small bodies through their adapters.
    {"nTSSG_cLocomotable_Construct", 0x27d550, 32, 0x7edcacd5, const_cast<uint8_t *>(&cLocomotable_Constructor)},
    {"nTSSG_cLocomotable_Destruct", 0x27d9a0, 32, 0x1fb275dc, const_cast<uint8_t *>(&cLocomotable_Destructor)},
    {"nTSSG_cLocomotable_WalkRecord_Destruct", 0x27dab0, 32, 0x1573275d, const_cast<uint8_t *>(&cLocomotable_WalkRecordDestructor)},
    {"nTSSG_cLocomotable_vf0", 0x27dbc0, 32, 0x7d8c9df4, reinterpret_cast<void *>(&Adapters::DeletingDestructor)},
    {"nTSSG_cLocomotable_Create", 0x284990, 32, 0xaa74530f, reinterpret_cast<void *>(&Adapters::Create)},
    {"nTSSG_cLocomotable_QueryInterface", 0x2876e0, 32, 0xb9c1dd2e, reinterpret_cast<void *>(&Adapters::QueryInterface)},
    {"nTSSG_cLocomotable_GetTypeInfo", 0x288000, 32, 0xa2c91ea2, reinterpret_cast<void *>(&Adapters::GetTypeInfo)},
    {"nTSSG_cLocomotable_Detach", 0x2873b0, 32, 0x3380b75f, reinterpret_cast<void *>(&Adapters::Detach)},
    {"nTSSG_cLocomotable_UpdateRequests", 0x287300, 32, 0x16e0cac9, reinterpret_cast<void *>(&Adapters::UpdateRequests)},
    {"nTSSG_cLocomotable_RunPrimitive", 0x287460, 32, 0x27cc6782, reinterpret_cast<void *>(&Adapters::RunPrimitive)},
    {"nTSSG_cLocomotable_IsKindOf", 0x287f60, 32, 0x442241fb, reinterpret_cast<void *>(&Adapters::IsKindOf)},
    {"nTSSG_cLocomotable_ShiftTimes", 0x27f3f0, 32, 0x36d7823d, reinterpret_cast<void *>(&Adapters::ShiftTimes)},
    {"nTSSG_cLocomotable_NotAdvancing", 0x285c50, 32, 0xa738bc16, reinterpret_cast<void *>(&Adapters::NotAdvancing)},
    {"nTSSG_cLocomotable_WalkLength", 0x284f50, 20, 0xb4e9de2b, reinterpret_cast<void *>(&Adapters::WalkLength)},
    {"nTSSG_cLocomotable_StartKey", 0x284ec0, 7, 0xa68112d9, reinterpret_cast<void *>(&Adapters::StartKey)},
    {"nTSSG_cLocomotable_Speed", 0x284ea0, 7, 0x5301b419, reinterpret_cast<void *>(&Adapters::Speed)},
    {"nTSSG_cLocomotable_EndPhase", 0x284ee0, 7, 0x8636510c, reinterpret_cast<void *>(&Adapters::EndPhase)},
    {"nTSSG_cLocomotable_Speed4C", 0x285070, 7, 0x0391685a, reinterpret_cast<void *>(&Adapters::Speed4C)},
    {"nTSSG_cLocomotable_EndFacing", 0x284f40, 7, 0xf611ce9a, reinterpret_cast<void *>(&Adapters::EndFacing)},

    // The last four (lane 261128a): the stream pair, ObjectRemoved and UpdateLayerTags.
    {"nTSSG_cLocomotable_ReadFromStream", 0x286530, 32, 0xad7639a6, reinterpret_cast<void *>(&Adapters::ReadFromStream)},
    {"nTSSG_cLocomotable_WriteToStream", 0x287820, 32, 0xdd6a14f4, reinterpret_cast<void *>(&Adapters::WriteToStream)},
    {"nTSSG_cLocomotable_ObjectRemoved", 0x287050, 32, 0xb431458a, reinterpret_cast<void *>(&Adapters::ObjectRemoved)},
    {"nTSSG_cLocomotable_UpdateLayerTags", 0x287cc0, 32, 0x72c24e51, reinterpret_cast<void *>(&Adapters::UpdateLayerTags)},
};
REGISTER_HOOKS(kHooks);

} // namespace
