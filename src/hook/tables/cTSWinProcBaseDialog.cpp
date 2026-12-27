#include "hook/hooks.h"
#include "ui/cTSWinProcBaseDialog.h"

namespace {

// cTSWinProcBaseDialog whole (an abstract base: the destructor body by its C name, the slot bodies through
// cTSWinProcBaseDialogAdapters). The bodies are folded (shared_vf_*) but only the dialog family references them: its
// derived classes (UI and object dialogs, and the game-built dialogs under them) call them directly.
const HookSpec kHooks[] = {
    {"cTSWinProcBaseDialog_OnGenMessage5", 0x7b2617, 25, 0x9df5ad80,
     reinterpret_cast<void *>(&cTSWinProcBaseDialogAdapters::OnGenMessage5)},
    {"cTSWinProcBaseDialog_OnGenMessage6", 0x7b264c, 15, 0x09ab7e0b,
     reinterpret_cast<void *>(&cTSWinProcBaseDialogAdapters::OnGenMessage6)},
    {"cTSWinProcBaseDialog_OnCommand", 0x7b2630, 28, 0xc09a9814,
     reinterpret_cast<void *>(&cTSWinProcBaseDialogAdapters::OnCommand)},
    {"cTSWinProcBaseDialog_OnCommandId", 0x7b24f0, 32, 0x37a757a3,
     reinterpret_cast<void *>(&cTSWinProcBaseDialogAdapters::OnCommandId)},
    {"cTSWinProcBaseDialog_OnCommandA", 0x7b2526, 15, 0x8a07fcf1,
     reinterpret_cast<void *>(&cTSWinProcBaseDialogAdapters::OnCommandA)},
    {"cTSWinProcBaseDialog_OnCommandB", 0x7b2517, 15, 0xc8b1d256,
     reinterpret_cast<void *>(&cTSWinProcBaseDialogAdapters::OnCommandB)},
    {"cTSWinProcBaseDialog_Destruct", 0x6c9659, 32, 0xf8ff849c, const_cast<uint8_t *>(&cTSWinProcBaseDialog_Destructor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
