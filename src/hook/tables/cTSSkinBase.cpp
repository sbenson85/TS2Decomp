#include "cas/cTSSkinBase.h"
#include "hook/hooks.h"

// nTSCASCore::cTSSkinBase (standalone shape): ctor 0xb72230 and dtor 0xb72ad0 are hooked so all 10 unreplaced
// subclasses construct and destroy their cTSSkinBase subobject through our code. Non-folded virtual slots and the
// +4 GetProduct adjustor thunk (0xb7b76c) remain hooked via cTSSkinBaseAdapters because the 10 unreplaced subclasses'
// vtables still point at them. Deleting destructor slot 30 (0xb730d0) and the +4/+8 QueryInterface/Release adjustor
// thunks (0xb7bc54, 0xb7bc5c, 0xb814f7, 0xb814ff) are referenced only by cTSSkinBase's unused game vtables and are
// trapped under Hooks.nTSCASCore_cTSSkinBase_Ctor=1. QueryInterface (0xb7bbe0) is hooked in QueryInterfaces.cpp.
namespace {
using nTSCASCore::cTSSkinBase;
using A = nTSCASCore::cTSSkinBaseAdapters;
const HookSpec kHooks[] = {
    {"nTSCASCore_GetZeroResourceKey", 0x4f8e50, 32, 0x015d6d54, reinterpret_cast<void *>(&nTSCASCore::GetZeroResourceKey)},
    {"nTSCASCore_cTSSkinBase_Ctor", 0xb72230, 32, 0x0ac4479e, reinterpret_cast<void *>(&A::Construct)},
    {"nTSCASCore_cTSSkinBase_Dtor", 0xb72ad0, 32, 0xec2417e4, reinterpret_cast<void *>(&A::Destruct)},
    {"nTSCASCore_cTSSkinBase_Release", 0xb814e0, 23, 0xa8b4b4c9, reinterpret_cast<void *>(&A::Release)},
    {"nTSCASCore_cTSSkinBase_SetGroup", 0xb81960, 12, 0x9849520c, reinterpret_cast<void *>(&A::SetGroup)},
    {"nTSCASCore_cTSSkinBase_GetName", 0xb7afe0, 12, 0xc15a4e7c, reinterpret_cast<void *>(&A::GetName)},
    {"nTSCASCore_cTSSkinBase_IsCustomContent", 0xb7ac70, 12, 0xce995240, reinterpret_cast<void *>(&A::IsCustomContent)},
    {"nTSCASCore_cTSSkinBase_GetAge", 0xb748f0, 5, 0x13c6b0a0, reinterpret_cast<void *>(&A::GetAge)},
    {"nTSCASCore_cTSSkinBase_GetGender", 0xb7a150, 5, 0x0add81e1, reinterpret_cast<void *>(&A::GetGender)},
    {"nTSCASCore_cTSSkinBase_GetSpecies", 0xb821b0, 17, 0xed1ea278, reinterpret_cast<void *>(&A::GetSpecies)},
    {"nTSCASCore_cTSSkinBase_SetProduct", 0xb81c10, 32, 0x2bebede3, reinterpret_cast<void *>(&A::SetProduct)},
    {"nTSCASCore_cTSSkinBase_WriteToPropertySet", 0xb78940, 32, 0x66149221, reinterpret_cast<void *>(&A::WriteToPropertySet)},
    {"nTSCASCore_cTSSkinBase_ReadFromPropertySet", 0xb7fec0, 32, 0xc743b3a1, reinterpret_cast<void *>(&A::ReadFromPropertySet)},
    {"nTSCASCore_cTSSkinBase_CopyFrom", 0xb76460, 32, 0x7303623c, reinterpret_cast<void *>(&A::CopyFrom)},
    {"nTSCASCore_cTSSkinBase_BinableGetProduct", 0xb7b76c, 8, 0x418e0498, reinterpret_cast<void *>(&A::BinableGetProduct)},
    {"nTSCASCore_cTSSkinBase_Describe", 0xb7a700, 32, 0x086cefc1, reinterpret_cast<void *>(&A::Describe)},
    {"nTSCASCore_cTSSkinBase_SetFamily", 0xb656f0, 14, 0x354eac45, reinterpret_cast<void *>(&A::SetFamily)},
    {"nTSCASCore_cTSSkinBase_SetAge", 0xb81770, 12, 0xffb77d6e, MemberAddress<&cTSSkinBase::SetAge>()},
    {"nTSCASCore_cTSSkinBase_SetCreator", 0xb817d0, 32, 0xe075ebc8, MemberAddress<&cTSSkinBase::SetCreator>()},
    {"nTSCASCore_cTSSkinBase_SetGender", 0xb81940, 10, 0xb459e44a, MemberAddress<&cTSSkinBase::SetGender>()},
    {"nTSCASCore_cTSSkinBase_SetGenetic", 0xb81950, 14, 0x2b1163c5, MemberAddress<&cTSSkinBase::SetGenetic>()},
    {"nTSCASCore_cTSSkinBase_SetName", 0xb81ab0, 32, 0x62180e90, MemberAddress<&cTSSkinBase::SetName>()},
    {"nTSCASCore_cTSSkinBase_SetPriority", 0xb81c00, 12, 0x9c6192db, MemberAddress<&cTSSkinBase::SetPriority>()},
};
REGISTER_HOOKS(kHooks);
} // namespace
