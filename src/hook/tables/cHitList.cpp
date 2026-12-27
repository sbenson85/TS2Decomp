#include "gz/cHitList.h"
#include "hook/hooks.h"

namespace {

using Adapters = cHitListAdapters;

const HookSpec kHooks[] = {
    {"cHitList_Create", 0xb2a32d, 22, 0x2e61de3c, reinterpret_cast<void *>(&cHitList::Create)},
    {"cHitList_Construct", 0xb3772a, 32, 0x5269a574, reinterpret_cast<void *>(&Adapters::Construct)},
    {"cHitList_Destruct", 0xb3775c, 32, 0xff91f4b1, reinterpret_cast<void *>(&Adapters::Destruct)},
    {"cHitList_DeletingDestructor", 0xb37799, 31, 0x0e34b8e3, reinterpret_cast<void *>(&Adapters::DeletingDestructor)},
    {"cHitList_RandomIndex", 0xb378f2, 29, 0x04987af3, reinterpret_cast<void *>(&Adapters::RandomIndex)},
    {"cHitList_QueryInterface", 0xb378c0, 32, 0xf9463d82, reinterpret_cast<void *>(&Adapters::QueryInterface)},
    {"cHitList_Release", 0xb37a2e, 23, 0x6b8a4bef, reinterpret_cast<void *>(&Adapters::Release)},
    {"cHitList_Add", 0xb377b8, 32, 0x2e893480, reinterpret_cast<void *>(&Adapters::Add)},
    {"cHitList_Remove", 0xb37a45, 32, 0xb3b97886, reinterpret_cast<void *>(&Adapters::Remove)},
    {"cHitList_Clear", 0xb37a8b, 23, 0x8ae73318, reinterpret_cast<void *>(&Adapters::Clear)},
    {"cHitList_SetCriterion", 0xb308d8, 16, 0x645675a2, reinterpret_cast<void *>(&Adapters::SetCriterion)},
    {"cHitList_Choose", 0xb377f4, 32, 0x36257c35, reinterpret_cast<void *>(&Adapters::Choose)},
    {"cHitList_GetCount", 0xb2f924, 7, 0x8b2c1de2, reinterpret_cast<void *>(&Adapters::GetCount)},
    {"cHitList_GetAt", 0xb378a4, 28, 0xa73539cc, reinterpret_cast<void *>(&Adapters::GetAt)},
    {"cHitList_SetAt", 0xb37afa, 32, 0x988c3eb2, reinterpret_cast<void *>(&Adapters::SetAt)},
    {"cHitList_RemoveAt", 0xb37aa2, 32, 0x20b592d9, reinterpret_cast<void *>(&Adapters::RemoveAt)},
    {"cHitList_Read", 0xb3790f, 32, 0xfb417179, reinterpret_cast<void *>(&Adapters::Read)},
    {"cHitList_Write", 0xb37b5b, 32, 0x2d8d0cd6, reinterpret_cast<void *>(&Adapters::Write)},
};
REGISTER_HOOKS(kHooks);

} // namespace
