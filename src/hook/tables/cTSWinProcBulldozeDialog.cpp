#include "hook/hooks.h"
#include "ui/cTSWinProcBulldozeDialog.h"

namespace {

using A = cTSWinProcBulldozeDialogAdapters;

// cTSWinProcBulldozeDialog whole (a real class: its constructor and destructor body by C names, its slots through the
// adapters). The deleting destructor (0x7b007b) is only the base vtable's and is trapped; slot 13 is the shared 0x5d6cc9
// body (the class overrides it with the same behaviour and the shared body stays the original's).
const HookSpec kHooks[] = {
    {"cTSWinProcBulldozeDialog_cTSWinProcBulldozeDialog", 0x7affb5, 32, 0x1fbe157e,
     const_cast<uint8_t *>(&cTSWinProcBulldozeDialog_Constructor)},
    {"cTSWinProcBulldozeDialog_Destruct", 0x7affff, 32, 0x45a58c88, const_cast<uint8_t *>(&cTSWinProcBulldozeDialog_Destructor)},
    {"cTSWinProcBulldozeDialog_ArrangeForLot", 0x7b009a, 32, 0xdf9c1ad2, reinterpret_cast<void *>(&A::ArrangeForLot)},
    {"cTSWinProcBulldozeDialog_vf8_3", 0x7b03ed, 32, 0x4deeff5d, reinterpret_cast<void *>(&A::LoadWindow)},
    {"cTSWinProcBulldozeDialog_QueryInterface", 0x7b04af, 32, 0xb66fa11e, reinterpret_cast<void *>(&A::QueryInterface)},
    {"cTSWinProcBulldozeDialog_vf8_4", 0x7b04f4, 32, 0xc4a35845, reinterpret_cast<void *>(&A::Show)},
    {"cTSWinProcBulldozeDialog_vf6", 0x7b060b, 32, 0x089fbb22, reinterpret_cast<void *>(&A::OnGenMessage5)},
    {"cTSWinProcBulldozeDialog_vf25", 0x7b0702, 32, 0x55f05e44, reinterpret_cast<void *>(&A::OnButton)},
    {"cTSWinProcBulldozeDialog_vf7", 0x7b0765, 32, 0xb482a70f, reinterpret_cast<void *>(&A::OnGenMessage6)},
};
REGISTER_HOOKS(kHooks);

} // namespace
