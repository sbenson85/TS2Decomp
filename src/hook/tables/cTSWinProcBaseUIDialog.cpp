#include "hook/hooks.h"
#include "ui/cTSWinProcBaseUIDialog.h"

// ts2core is a static library: name the class's constructor so its object is pulled in (the rows use the C aliases).
#pragma comment(linker, "/include:??0cTSWinProcBaseUIDialog@@QAE@XZ")

namespace {

// cTSWinProcBaseUIDialog whole (a real class: its constructor and destructor body by C names).
const HookSpec kHooks[] = {
    {"cTSWinProcBaseUIDialog_cTSWinProcBaseUIDialog", 0x7baa07, 32, 0x09c8e148,
     const_cast<uint8_t *>(&cTSWinProcBaseUIDialog_Constructor)},
    {"cTSWinProcBaseUIDialog_Destruct", 0x6c969d, 32, 0xf8ff849c,
     const_cast<uint8_t *>(&cTSWinProcBaseUIDialog_Destructor)},
    {"cTSWinProcBaseUIDialog_DeletingDestructor", 0x7baa3d, 31, 0x916799c6,
     reinterpret_cast<void *>(&cTSWinProcBaseUIDialogAdapters::DeletingDestructor)},
    {"cTSWinProcBaseUIDialog_LoadWindow", 0x7baac4, 32, 0xa2372696,
     reinterpret_cast<void *>(&cTSWinProcBaseUIDialogAdapters::LoadWindow)},
    {"cTSWinProcBaseUIDialog_RunModal", 0x7baa5c, 32, 0x2135128a,
     reinterpret_cast<void *>(&cTSWinProcBaseUIDialogAdapters::RunModal)},
};
REGISTER_HOOKS(kHooks);

} // namespace
