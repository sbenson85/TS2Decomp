#include "hook/hooks.h"
#include "ui/cTSWinProcUCPSubPanel.h"

namespace {

using A = cTSWinProcUCPSubPanelAdapters;

// cTSWinProcUCPSubPanel whole (a real class: its constructor and destructor body by C names, its slots through the
// adapters). The deleting destructor (0x671f80) is only the base vtable's and is trapped; the face's slots 3 to 6, 9
// to 15 are shared bodies, not hooked.
const HookSpec kHooks[] = {
    {"cTSWinProcUCPSubPanel_cTSWinProcUCPSubPanel", 0x671ce6, 32, 0xff35bb45,
     const_cast<uint8_t *>(&cTSWinProcUCPSubPanel_Constructor)},
    {"cTSWinProcUCPSubPanel_Destruct", 0x671e9b, 32, 0xfc28c5ae,
     const_cast<uint8_t *>(&cTSWinProcUCPSubPanel_Destructor)},
    {"cTSWinProcUCPSubPanel_vf6", 0x67382b, 32, 0x5b26b8e6, reinterpret_cast<void *>(&A::OnGenMessage5)},
    {"cTSWinProcUCPSubPanel_vf7", 0x67434e, 32, 0x99288456, reinterpret_cast<void *>(&A::OnGenMessage6)},
    {"cTSWinProcUCPSubPanel_vf8_7", 0x672d26, 32, 0xcf06eba2, reinterpret_cast<void *>(&A::SetShown)},
    {"cTSWinProcUCPSubPanel_vf8_8", 0x6729ec, 18, 0x7b87dea6, reinterpret_cast<void *>(&A::IsShown)},
};
REGISTER_HOOKS(kHooks);

} // namespace
