#include "hook/hooks.h"
#include "ui/cTSWinProcOptionsPanelGameplay.h"

#pragma comment(linker, "/include:??0cTSWinProcOptionsPanelGameplay@@QAE@XZ")

namespace {

using Adapters = cTSWinProcOptionsPanelGameplayAdapters;

const HookSpec kHooks[] = {
    {"cTSWinProcOptionsPanelGameplay_ctor", 0x650bd2, 32, 0x30b5c906,
     const_cast<uint8_t *>(&cTSWinProcOptionsPanelGameplay_Constructor)},
    {"cTSWinProcOptionsPanelGameplay_dtor", 0x650c1d, 32, 0x6ad4b34c,
     const_cast<uint8_t *>(&cTSWinProcOptionsPanelGameplay_Destructor)},
    {"cTSWinProcOptionsPanelGameplay_DeletingDestructor", 0x650c6e, 31, 0xd377dc3e,
     reinterpret_cast<void *>(&Adapters::DeletingDestructor)},
    {"cTSWinProcOptionsPanelGameplay_Create", 0x650c8d, 32, 0x303af899,
     reinterpret_cast<void *>(&cTSWinProcOptionsPanelGameplay::Create)},
    {"cTSWinProcOptionsPanelGameplay_QueryInterface", 0x650cd0, 32, 0x7be31acb,
     reinterpret_cast<void *>(&Adapters::QueryInterface)},
    {"cTSWinProcOptionsPanelGameplay_OnGenMessage5", 0x6511db, 32, 0x044074fe,
     reinterpret_cast<void *>(&Adapters::OnGenMessage5)},
    {"cTSWinProcOptionsPanelGameplay_OnButtonClick", 0x651388, 32, 0xceae7c75,
     reinterpret_cast<void *>(&Adapters::OnButtonClick)},
    {"cTSWinProcOptionsPanelGameplay_ResetDefaults", 0x650e0d, 32, 0x1ee4606d,
     reinterpret_cast<void *>(&Adapters::ResetDefaults)},
    {"cTSWinProcOptionsPanelGameplay_Update", 0x650d25, 32, 0x7d7e2bba, reinterpret_cast<void *>(&Adapters::Update)},
    {"cTSWinProcOptionsPanelGameplay_OpenKissingPointsCodesDialog", 0x651162, 32, 0xc9b53a19,
     reinterpret_cast<void *>(&cTSWinProcOptionsPanelGameplay::OpenKissingPointsCodesDialog)},
};
REGISTER_HOOKS(kHooks);

} // namespace
