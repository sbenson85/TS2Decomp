#include "hook/hooks.h"
#include "ui/cTSWinProcGroupNameDialog.h"

namespace {

using A = cTSWinProcGroupNameDialogAdapters;

// cTSWinProcGroupNameDialog whole (a real class: constructor and destructor body by C names, slots through the
// adapters). The deleting destructor (0x6e6c85) is only the base vtable's and is trapped; slot 13 is the shared 0x62d007
// body and slot 29 the shared 0x145770 getter (the class overrides both with the same behaviour; the shared bodies stay).
const HookSpec kHooks[] = {
    {"cTSWinProcGroupNameDialog_cTSWinProcGroupNameDialog", 0x6e6709, 32, 0x5199bfea,
     const_cast<uint8_t *>(&cTSWinProcGroupNameDialog_Constructor)},
    {"cTSWinProcGroupNameDialog_Destruct", 0x6e69de, 32, 0x1163ec36, const_cast<uint8_t *>(&cTSWinProcGroupNameDialog_Destructor)},
    {"cTSWinProcGroupNameDialog_vf3", 0x6e793d, 32, 0x35b7dfa9, reinterpret_cast<void *>(&A::DoWinProcMessage)},
    {"cTSWinProcGroupNameDialog_vf27", 0x6e7d60, 32, 0x0b7d50a2, reinterpret_cast<void *>(&A::Attach)},
    {"cTSWinProcGroupNameDialog_vf31", 0x6e84a3, 32, 0xa7052349, reinterpret_cast<void *>(&A::Cancel)},
    {"cTSWinProcGroupNameDialog_vf30", 0x6e8a2f, 32, 0xfef0b1d7, reinterpret_cast<void *>(&A::Accept)},
    {"cTSWinProcGroupNameDialog_vf28", 0x6e976a, 32, 0xec36f04f, reinterpret_cast<void *>(&A::Show)},
    {"cTSWinProcGroupNameDialog_vf26", 0x6e99f5, 23, 0x695c8909, reinterpret_cast<void *>(&A::Detach)},
    {"cTSWinProcGroupNameDialog_vf6", 0x6e9e4d, 32, 0xad7c7e65, reinterpret_cast<void *>(&A::OnGenMessage5)},
    {"cTSWinProcGroupNameDialog_vf25", 0x6ea4da, 32, 0x32aa379a, reinterpret_cast<void *>(&A::OnButton)},
    {"cTSWinProcGroupNameDialog_vf7", 0x6ea727, 32, 0x7831818c, reinterpret_cast<void *>(&A::OnGenMessage6)},
};
REGISTER_HOOKS(kHooks);

} // namespace
