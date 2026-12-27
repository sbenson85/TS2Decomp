#include "hook/hooks.h"
#include "ui/cTSWinProcBaseObjectDialog.h"

namespace {

using A = cTSWinProcBaseObjectDialogAdapters;

// cTSWinProcBaseObjectDialog whole (a real class: its constructor and destructor body by C names, its slots through
// the adapters). The deleting destructor (0x7c3838) is only the base vtable's and is trapped; the face's slots 3, 4, 7
// and 12 are shared bodies, not hooked.
const HookSpec kHooks[] = {
    {"cTSWinProcBaseObjectDialog_cTSWinProcBaseObjectDialog", 0x7c37dc, 32, 0x28178459,
     const_cast<uint8_t *>(&cTSWinProcBaseObjectDialog_Constructor)},
    {"cTSWinProcBaseObjectDialog_Destruct", 0x7c3826, 18, 0x501b608b,
     const_cast<uint8_t *>(&cTSWinProcBaseObjectDialog_Destructor)},
    {"cTSWinProcBaseObjectDialog_vf27", 0x7c39a8, 19, 0x25985d02, reinterpret_cast<void *>(&A::OnCommandA)},
    {"cTSWinProcBaseObjectDialog_vf28", 0x7c3995, 19, 0xa602fd61, reinterpret_cast<void *>(&A::OnCommandB)},
    {"cTSWinProcBaseObjectDialog_vf29", 0x7c38c5, 32, 0x4738b915, reinterpret_cast<void *>(&A::LoadWindows)},
    {"cTSWinProcBaseObjectDialog_vf12_5", 0x7c3a08, 14, 0xbe58f5db, reinterpret_cast<void *>(&A::SetTarget)},
    {"cTSWinProcBaseObjectDialog_vf12_6", 0x7c3a16, 32, 0xa5956a2a, reinterpret_cast<void *>(&A::Bind)},
    {"cTSWinProcBaseObjectDialog_vf12_8", 0x7c3a77, 32, 0x06178cad, reinterpret_cast<void *>(&A::Show)},
    {"cTSWinProcBaseObjectDialog_vf12_9", 0x7c3857, 20, 0x5d06105c, reinterpret_cast<void *>(&A::Accept)},
    {"cTSWinProcBaseObjectDialog_vf12_10", 0x7c3a00, 8, 0xd1e3719d, reinterpret_cast<void *>(&A::MarkClosed)},
    {"cTSWinProcBaseObjectDialog_vf12_11", 0x7c386b, 32, 0x446328af, reinterpret_cast<void *>(&A::GetName)},
};
REGISTER_HOOKS(kHooks);

} // namespace
