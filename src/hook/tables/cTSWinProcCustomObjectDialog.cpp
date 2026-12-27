#include "hook/hooks.h"
#include "ui/cTSWinProcCustomObjectDialog.h"

namespace {

using A = cTSWinProcCustomObjectDialogAdapters;

// cTSWinProcCustomObjectDialog whole (a real class: constructor and destructor body by C names, slots and helpers
// through the adapters; the list's row comparator is a static member of the same convention as the original).
const HookSpec kHooks[] = {
    {"cTSWinProcCustomObjectDialog_cTSWinProcCustomObjectDialog", 0x769d5b, 32, 0xe46e24df, const_cast<uint8_t *>(&cTSWinProcCustomObjectDialog_Constructor)},
    {"cTSWinProcCustomObjectDialog_Destruct", 0x769dd7, 32, 0x3808bc9e, const_cast<uint8_t *>(&cTSWinProcCustomObjectDialog_Destructor)},
    {"cTSWinProcCustomObjectDialog_vf5", 0x769edc, 32, 0xa9113d7f, reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cTSWinProcCustomObjectDialog_ReadCustomObjectSettings", 0x769efe, 32, 0xdebf83d3, reinterpret_cast<void *>(&A::ReadCustomObjectSettings)},
    {"cTSWinProcCustomObjectDialog_SetUpListBox", 0x76a37d, 32, 0x87f510fa, reinterpret_cast<void *>(&A::SetUpListBox)},
    {"cTSWinProcCustomObjectDialog_BuildEntryDetails", 0x76a4c3, 32, 0x9624dae8, reinterpret_cast<void *>(&A::BuildEntryDetails)},
    {"cTSWinProcCustomObjectDialog_vf28", 0x76acbf, 32, 0x764a71d5, reinterpret_cast<void *>(&A::GetEntryName)},
    {"cTSWinProcCustomObjectDialog_vf26", 0x76adbc, 32, 0x46c46896, reinterpret_cast<void *>(&A::LoadDialog)},
    {"cTSWinProcCustomObjectDialog_CompareRows", 0x76ae88, 32, 0x92ad80a2, reinterpret_cast<void *>(&cTSWinProcCustomObjectDialog::CompareRows)},
    {"cTSWinProcCustomObjectDialog_ShowEntryDetails", 0x76af47, 32, 0xbe50820a, reinterpret_cast<void *>(&A::ShowEntryDetails)},
    {"cTSWinProcCustomObjectDialog_vf27", 0x76b05c, 32, 0xa7be2b29, reinterpret_cast<void *>(&A::ShowModal)},
    {"cTSWinProcCustomObjectDialog_vf6", 0x76b1e0, 32, 0xee2799ed, reinterpret_cast<void *>(&A::OnGenMessage5)},
    {"cTSWinProcCustomObjectDialog_vf25", 0x76b531, 32, 0x2b929c68, reinterpret_cast<void *>(&A::OnButton)},
    {"cTSWinProcCustomObjectDialog_vf13", 0x76b64a, 32, 0xfceeec89, reinterpret_cast<void *>(&A::OnCommand)},
    {"cTSWinProcCustomObjectDialog_vf7", 0x76b6bf, 32, 0xc536baf2, reinterpret_cast<void *>(&A::OnGenMessage6)},
};
REGISTER_HOOKS(kHooks);

} // namespace
