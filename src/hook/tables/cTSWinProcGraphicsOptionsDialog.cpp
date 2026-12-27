#include "hook/hooks.h"
#include "ui/cTSWinProcGraphicsOptionsDialog.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSWinProcGraphicsOptionsDialog_Construct", 0x7ae819, 32, 0x21b3ddf4, const_cast<uint8_t *>(&cTSWinProcGraphicsOptionsDialog_Constructor)},
    {"cTSWinProcGraphicsOptionsDialog_Destruct", 0x7ae8d7, 32, 0xba231766, const_cast<uint8_t *>(&cTSWinProcGraphicsOptionsDialog_Destructor)},
    {"cTSWinProcGraphicsOptionsDialog_DeletingDestruct", 0x7ae935, 31, 0x22baa1a3, reinterpret_cast<void *>(&cTSWinProcGraphicsOptionsDialogAdapters::DeletingDestruct)},
    {"cTSWinProcGraphicsOptionsDialog_QueryInterface", 0x7af847, 32, 0x6d53b6c2, reinterpret_cast<void *>(&cTSWinProcGraphicsOptionsDialogAdapters::QueryInterface)},
    {"cTSWinProcGraphicsOptionsDialog_DoWinProcMessage", 0x7af3ae, 32, 0x0d616da7, reinterpret_cast<void *>(&cTSWinProcGraphicsOptionsDialogAdapters::DoWinProcMessage)},
    {"cTSWinProcGraphicsOptionsDialog_OnGenMessage5", 0x7afc79, 32, 0x539ead9f, reinterpret_cast<void *>(&cTSWinProcGraphicsOptionsDialogAdapters::OnGenMessage5)},
    {"cTSWinProcGraphicsOptionsDialog_OnGenMessage6", 0x7afeee, 9, 0x0328fdff, reinterpret_cast<void *>(&cTSWinProcGraphicsOptionsDialogAdapters::OnGenMessage6)},
    {"cTSWinProcGraphicsOptionsDialog_OnCommand", 0x7afebb, 32, 0xae241e2b, reinterpret_cast<void *>(&cTSWinProcGraphicsOptionsDialogAdapters::OnCommand)},
    {"cTSWinProcGraphicsOptionsDialog_OnButtonCommand", 0x7afdea, 32, 0x22165cf4, reinterpret_cast<void *>(&cTSWinProcGraphicsOptionsDialogAdapters::OnButtonCommand)},
    {"cTSWinProcGraphicsOptionsDialog_OnSliderCommand", 0x7afef7, 32, 0xb2bcac65, reinterpret_cast<void *>(&cTSWinProcGraphicsOptionsDialogAdapters::OnSliderCommand)},
    {"cTSWinProcGraphicsOptionsDialog_LoadDialog", 0x7af45b, 32, 0x3392deb8, reinterpret_cast<void *>(&cTSWinProcGraphicsOptionsDialogAdapters::LoadDialog)},
    {"cTSWinProcGraphicsOptionsDialog_ShowModal", 0x7afb98, 32, 0x96878570, reinterpret_cast<void *>(&cTSWinProcGraphicsOptionsDialogAdapters::ShowModal)},
    {"cTSWinProcGraphicsOptionsDialog_AddOptionControl", 0x7ae97d, 32, 0x993a4365, reinterpret_cast<void *>(&cTSWinProcGraphicsOptionsDialogAdapters::AddOptionControl)},
    {"cTSWinProcGraphicsOptionsDialog_ApplySettings", 0x7af189, 32, 0x9b5c067b, reinterpret_cast<void *>(&cTSWinProcGraphicsOptionsDialogAdapters::ApplySettings)},
    {"cTSWinProcGraphicsOptionsDialog_ParseOptionKeyCallback", 0x7af5ca, 32, 0x0c14ae53, reinterpret_cast<void *>(&cTSWinProcGraphicsOptionsDialog::ParseOptionKeyCallback)},
    {"cTSWinProcGraphicsOptionsDialog_SyncFromSettings", 0x7af88c, 32, 0xceb0658c, reinterpret_cast<void *>(&cTSWinProcGraphicsOptionsDialogAdapters::SyncFromSettings)},
};
REGISTER_HOOKS(kHooks);

} // namespace
