#include "hook/hooks.h"
#include "rz/cRZWinProc4.h"

namespace {

// cRZWinProc4 whole (a real class: its constructor and destructor by C names, its slots through cRZWinProc4Adapters;
// AddRef, slot 4 and the handler slots 6 to 24 are folded bodies, not hooked; QueryInterface is QueryInterfaces.cpp's).
const HookSpec kHooks[] = {
    {"cRZWinProc4_cRZWinProc4", 0xb6d920, 16, 0x645c43eb, const_cast<uint8_t *>(&cRZWinProc4_Constructor)},
    {"cRZWinProc4_Destruct", 0xb6d930, 7, 0x8a2e0cf5, const_cast<uint8_t *>(&cRZWinProc4_Destructor)},
    {"cRZWinProc4_DeletingDestructor", 0xb6d940, 32, 0x09a971e7,
     reinterpret_cast<void *>(&cRZWinProc4Adapters::DeletingDestructor)},
    {"cRZWinProc4_Release", 0xb6e050, 21, 0xdb7050b3, reinterpret_cast<void *>(&cRZWinProc4Adapters::Release)},
    {"cRZWinProc4_DoWinProcMessage", 0xb6dbc0, 32, 0x2432afc4,
     reinterpret_cast<void *>(&cRZWinProc4Adapters::DoWinProcMessage)},
    {"SendMessageToWindow", 0xb6e1d0, 23, 0x95edbf32, reinterpret_cast<void *>(&SendMessageToWindow)},
};
REGISTER_HOOKS(kHooks);

} // namespace
