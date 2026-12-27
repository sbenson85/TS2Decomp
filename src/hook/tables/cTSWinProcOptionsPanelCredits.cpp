#include "hook/hooks.h"
#include "ui/cTSWinProcOptionsPanelCredits.h"

#pragma comment(linker, "/include:??0cTSWinProcOptionsPanelCredits@@QAE@XZ")

namespace {

using Adapters = cTSWinProcOptionsPanelCreditsAdapters;

const HookSpec kHooks[] = {
    {"cTSWinProcOptionsPanelCredits_ctor", 0x6532a4, 32, 0xf7d443a6,
     const_cast<uint8_t *>(&cTSWinProcOptionsPanelCredits_Constructor)},
    {"cTSWinProcOptionsPanelCredits_dtor", 0x65331a, 32, 0xaac04bed,
     const_cast<uint8_t *>(&cTSWinProcOptionsPanelCredits_Destructor)},
    {"cTSWinProcOptionsPanelCredits_DeletingDestructor", 0x6533a1, 31, 0x519a9ed8,
     reinterpret_cast<void *>(&Adapters::DeletingDestructor)},
    {"cTSWinProcOptionsPanelCredits_Create", 0x6533ea, 32, 0x5cec3e01,
     reinterpret_cast<void *>(&cTSWinProcOptionsPanelCredits::Create)},
    {"cTSWinProcOptionsPanelCredits_QueryInterface", 0x65342d, 32, 0x42cb103f,
     reinterpret_cast<void *>(&Adapters::QueryInterface)},
    {"cTSWinProcOptionsPanelCredits_DoWinProcMessage", 0x6533c0, 32, 0x4e12939d,
     reinterpret_cast<void *>(&Adapters::DoWinProcMessage)},
    {"cTSWinProcOptionsPanelCredits_OnGenMessage5", 0x653742, 32, 0x5a075109,
     reinterpret_cast<void *>(&Adapters::OnGenMessage5)},
    {"cTSWinProcOptionsPanelCredits_OnGenMessage6", 0x653c23, 32, 0xcab65527,
     reinterpret_cast<void *>(&Adapters::OnGenMessage6)},
    {"cTSWinProcOptionsPanelCredits_OnTick", 0x653c9a, 32, 0x29f050cc,
     reinterpret_cast<void *>(&Adapters::OnTick)},
    {"cTSWinProcOptionsPanelCredits_StartCreditsMusic", 0x6534a8, 32, 0x9309ca7a,
     reinterpret_cast<void *>(&Adapters::StartCreditsMusic)},
    {"cTSWinProcOptionsPanelCredits_StopCreditsMusic", 0x6535f8, 32, 0xcb62127d,
     reinterpret_cast<void *>(&Adapters::StopCreditsMusic)},
    {"cTSWinProcOptionsPanelCredits_SetShown", 0x653482, 32, 0x401e5808,
     reinterpret_cast<void *>(&Adapters::SetShown)},
    {"cTSWinProcOptionsPanelCredits_AppendFormattedCreditsLine", 0x653668, 32, 0x7e5462aa,
     reinterpret_cast<void *>(&Adapters::AppendFormattedCreditsLine)},
};
REGISTER_HOOKS(kHooks);

} // namespace
