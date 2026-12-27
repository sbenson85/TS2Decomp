#include "hook/hooks.h"
#include "ui/cTSWinProcOptionsSubPanel.h"

#pragma comment(linker, "/include:??0cTSWinProcOptionsSubPanel@@QAE@XZ")

namespace {

using Adapters = cTSWinProcOptionsSubPanelAdapters;

const HookSpec kHooks[] = {
    {"cTSWinProcOptionsSubPanel_ctor", 0x64740d, 32, 0x583ea6f9,
     const_cast<uint8_t *>(&cTSWinProcOptionsSubPanel_Constructor)},
    {"cTSWinProcOptionsSubPanel_dtor", 0x6475d9, 32, 0x9cf5f1dc,
     const_cast<uint8_t *>(&cTSWinProcOptionsSubPanel_Destructor)},
    {"cTSWinProcOptionsSubPanel_DeletingDestructor", 0x647671, 31, 0xa0344dd1,
     reinterpret_cast<void *>(&Adapters::DeletingDestructor)},
    {"cTSWinProcOptionsSubPanel_OnGenMessage5", 0x649c59, 32, 0xd5be86f3,
     reinterpret_cast<void *>(&Adapters::OnGenMessage5)},
    {"cTSWinProcOptionsSubPanel_OnGenMessage6", 0x64a74a, 32, 0xfe1d4729,
     reinterpret_cast<void *>(&Adapters::OnGenMessage6)},
    {"cTSWinProcOptionsSubPanel_Update", 0x648aab, 32, 0x6018de7d, reinterpret_cast<void *>(&Adapters::Update)},
    {"cTSWinProcOptionsSubPanel_SetShown", 0x6491e0, 32, 0x5f1e02bd, reinterpret_cast<void *>(&Adapters::SetShown)},
    {"cTSWinProcOptionsSubPanel_RegisterOptionGroups", 0x6485e4, 32, 0x2e4e71fc,
     reinterpret_cast<void *>(&Adapters::RegisterOptionGroups)},
};
REGISTER_HOOKS(kHooks);

} // namespace
