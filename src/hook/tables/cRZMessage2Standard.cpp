#include "hook/hooks.h"
#include "rz/cRZMessage2Standard.h"

namespace {

// A slot row: the adapter running our member qualified (the header).
#define A(name) reinterpret_cast<void *>(&cRZMessage2StandardAdapters::name)

const HookSpec kHooks[] = {
    {"cRZMessage2Standard_QueryInterface", 0x1c0660, 32, 0x00a7a7a2, A(QueryInterface)},
    {"cRZMessage2Standard_Release", 0x1c0804, 26, 0x76d5541f, A(Release)},
    {"cRZMessage2Standard_SetId", 0x1c0915, 32, 0x408619fb, A(SetType)},
    {"cRZMessage2Standard_IdEquals", 0x1c03c8, 22, 0x46aedf4f, A(IsEqual)},
    {"cRZMessage2Standard_IdLess", 0x1c03de, 22, 0xc9ee2aef, A(IsLess)},
    {"cRZMessage2Standard_HasValue0", 0x1c05a0, 8, 0x17fae022, A(HasData1)},
    {"cRZMessage2Standard_SetValue0", 0x1c0874, 14, 0xe116976d, A(SetData1)},
    {"cRZMessage2Standard_HasValue1", 0x1c05a8, 9, 0x44dd043d, A(HasData2)},
    {"cRZMessage2Standard_SetValue1", 0x1c0882, 14, 0x0da43500, A(SetData2)},
    {"cRZMessage2Standard_HasValue2", 0x1c05b1, 9, 0xfc616358, A(HasData3)},
    {"cRZMessage2Standard_SetValue2", 0x1c0890, 14, 0x80d2e0cc, A(SetData3)},
    {"cRZMessage2Standard_HasValue3", 0x1c05ba, 9, 0x61b65be1, A(HasData4)},
    {"cRZMessage2Standard_SetValue3", 0x1c089e, 14, 0x5b81a532, A(SetData4)},
    {"cRZMessage2Standard_HasPtr20", 0x1c05e0, 9, 0xcbbf936a, A(HasString)},
    {"cRZMessage2Standard_HasPtr24", 0x1c05cc, 7, 0xd9ee9219, A(HasIGZUnknown)},
    {"cRZMessage2Standard_Construct", 0x1c033d, 32, 0xab21270b, const_cast<uint8_t *>(&cRZMessage2Standard_Constructor)},
    {"cRZMessage2Standard_Destruct", 0x1c0388, 32, 0xbc668bec, const_cast<uint8_t *>(&cRZMessage2Standard_Destructor)},
    {"cRZMessage2Standard_Create", 0x1c04ea, 32, 0x30fdc03c, A(Create)},
    {"cRZMessage2Standard_GetString", 0x1c05f4, 26, 0xdbc89fcf, A(GetString)},
    {"cRZMessage2Standard_SetString", 0x1c08f2, 32, 0xac1c627c, A(SetString)},
    {"cRZMessage2Standard_SetObject", 0x1c08cf, 32, 0x632c5d4d, A(SetIGZUnknown)},
    {"cRZMessage2Standard_HasExtra", 0x1c05c3, 9, 0xd90a3c84, A(HasExtra)},
    {"cRZMessage2Standard_GetExtra", 0x1c0582, 29, 0x6c4f7102, A(GetExtra)},
    {"cRZMessage2Standard_SetExtra", 0x1c08ac, 32, 0xc825c883, A(SetExtra)},
    {"cRZMessage2Standard_DeletingDestructor", 0x1c042a, 32, 0x02b5f86e, A(DeletingDestructor)},
    {"cRZMessage2Standard_Create", 0x1c0560, 22, 0x66dd0971,
     reinterpret_cast<void *>(static_cast<cRZMessage2Standard *(__cdecl *)()>(&cRZMessage2Standard::Create))},
};
#undef A
REGISTER_HOOKS(kHooks);

} // namespace
