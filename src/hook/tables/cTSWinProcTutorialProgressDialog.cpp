#include "hook/hooks.h"
#include "ui/cTSWinProcTutorialProgressDialog.h"

namespace {

const HookSpec kHooks[] = {
    {"ui_text_SetChildCaption", 0x935247, 32, 0xe4a84bc9, reinterpret_cast<void *>(&ui_text::SetChildCaption)},
    {"cTSWinProcTutorialProgressDialog_Construct", 0x7c8773, 32, 0x47bb6dd4, const_cast<uint8_t *>(&cTSWinProcTutorialProgressDialog_Constructor)},
    {"cTSWinProcTutorialProgressDialog_Destruct", 0x7c87b1, 32, 0x50112735, const_cast<uint8_t *>(&cTSWinProcTutorialProgressDialog_Destructor)},
    {"cTSWinProcTutorialProgressDialog_DeletingDestruct", 0x7c881d, 31, 0x3d7360c6, reinterpret_cast<void *>(&cTSWinProcTutorialProgressDialogAdapters::DeletingDestruct)},
    {"cTSWinProcTutorialProgressDialog_DoWinProcMessage", 0x7c883c, 32, 0xef23407a, reinterpret_cast<void *>(&cTSWinProcTutorialProgressDialogAdapters::DoWinProcMessage)},
    {"cTSWinProcTutorialProgressDialog_OnGenMessage5", 0x7c9350, 17, 0x174f8373, reinterpret_cast<void *>(&cTSWinProcTutorialProgressDialogAdapters::OnGenMessage5)},
    {"cTSWinProcTutorialProgressDialog_OnCommand", 0x7c9361, 32, 0xcf078a66, reinterpret_cast<void *>(&cTSWinProcTutorialProgressDialogAdapters::OnCommand)},
    {"cTSWinProcTutorialProgressDialog_Dismiss", 0x7c9348, 8, 0xa4c4d591, reinterpret_cast<void *>(&cTSWinProcTutorialProgressDialogAdapters::Dismiss)},
    {"cTSWinProcTutorialProgressDialog_Show", 0x7c8947, 32, 0x4dadd45a, reinterpret_cast<void *>(&cTSWinProcTutorialProgressDialogAdapters::Show)},
    {"cTSWinProcTutorialProgressDialog_Unload", 0x7c8891, 32, 0x9c195146, reinterpret_cast<void *>(&cTSWinProcTutorialProgressDialogAdapters::Unload)},
    {"cTSWinProcTutorialProgressDialog_SetShown", 0x7c8924, 32, 0xc3bf8c96, reinterpret_cast<void *>(&cTSWinProcTutorialProgressDialogAdapters::SetShown)},
};
REGISTER_HOOKS(kHooks);

} // namespace
