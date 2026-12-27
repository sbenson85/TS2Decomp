#include "hook/hooks.h"
#include "ui/cTSWinProcWallChooser.h"

namespace {

using W = cTSWinProcWallChooserAdapters;

const HookSpec kHooks[] = {
    {"cTSWinProcWallChooser_cTSWinProcWallChooser", 0x671d27, 32, 0x7eb47d3b,
     const_cast<uint8_t *>(&cTSWinProcWallChooser_Constructor)},
    {"cTSWinProcWallChooser_Destruct", 0x671ef1, 32, 0xb2ce16ff,
     const_cast<uint8_t *>(&cTSWinProcWallChooser_Destructor)},
    {"cTSWinProcWallChooser_vf5", 0x671f9f, 31, 0xf9b90bcb, reinterpret_cast<void *>(&W::DeletingDestructor)},
    {"cTSWinProcWallChooser_QueryInterface", 0x672ada, 32, 0x7b7e35fa, reinterpret_cast<void *>(&W::QueryInterface)},
    {"cTSWinProcWallChooser_vf3", 0x67255c, 32, 0x5cd0ce80, reinterpret_cast<void *>(&W::DoWinProcMessage)},
    {"cTSWinProcWallChooser_vf6", 0x673855, 32, 0xbf07fe42, reinterpret_cast<void *>(&W::OnGenMessage5)},
    {"cTSWinProcWallChooser_vf17", 0x6747a9, 23, 0xa7a650a0, reinterpret_cast<void *>(&W::OnMouseDown)},
    {"cTSWinProcWallChooser_vf25", 0x673c74, 32, 0x4c6f7827, reinterpret_cast<void *>(&W::OnButtonClick)},
    {"cTSWinProcWallChooser_vf8_3", 0x672d65, 32, 0x0ac44126, reinterpret_cast<void *>(&W::ChooseView)},
};
REGISTER_HOOKS(kHooks);

} // namespace
