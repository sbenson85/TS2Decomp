#include "hook/hooks.h"
#include "world/cTSPatternBase.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSPatternBase_cTSPatternBase", 0xc9f920, 32, 0xb6e8c57f, reinterpret_cast<void *>(&cTSPatternBaseAdapters::Constructor)},
    {"cTSPatternBase_dtor", 0xc9ff70, 32, 0x37131884, reinterpret_cast<void *>(&cTSPatternBaseAdapters::Destructor)},
    {"cTSPatternBase_DeletingDestructor", 0xca05c0, 32, 0xdd785fe5, reinterpret_cast<void *>(&cTSPatternBaseAdapters::DeletingDestructor)},
    {"cTSPatternBase_QueryInterface", 0xca3030, 32, 0x9e6daabc, reinterpret_cast<void *>(&cTSPatternBaseAdapters::QueryInterface)},
    {"cTSPatternBase_Release", 0xca4610, 23, 0x0f6b86d2, reinterpret_cast<void *>(&cTSPatternBaseAdapters::Release)},
    {"cTSPatternBase_GetKey", 0xca2860, 14, 0x397d3262, reinterpret_cast<void *>(&cTSPatternBaseAdapters::GetKey)},
    {"cTSPatternBase_SetKey", 0xca47f0, 16, 0x4568e5a7, reinterpret_cast<void *>(&cTSPatternBaseAdapters::SetKey)},
    {"cTSPatternBase_SetType", 0xca4960, 12, 0x07a217b7, reinterpret_cast<void *>(&cTSPatternBaseAdapters::SetType)},
    {"cTSPatternBase_SaveToPropertySet", 0xca1bc0, 32, 0xd2398844, reinterpret_cast<void *>(&cTSPatternBaseAdapters::SaveToPropertySet)},
    {"cTSPatternBase_LoadFromPropertySet", 0xca3a60, 32, 0x575c2cb3, reinterpret_cast<void *>(&cTSPatternBaseAdapters::LoadFromPropertySet)},
    {"cTSPatternBase_CopyFrom", 0xca0f60, 32, 0x1e5846d4, reinterpret_cast<void *>(&cTSPatternBaseAdapters::CopyFrom)},
    {"cTSPatternBase_SetNicenessMultiplier", 0xca4850, 14, 0x859aebb6, reinterpret_cast<void *>(&cTSPatternBaseAdapters::SetNicenessMultiplier)},
    {"cTSPatternBase_SetDescription", 0xca4710, 32, 0x4e139d27, MemberAddress(&cTSPatternBase::SetDescription)},
    {"cTSPatternBase_SetName", 0xca4810, 32, 0xd236404c, MemberAddress(&cTSPatternBase::SetName)},
};
REGISTER_HOOKS(kHooks);

} // namespace
