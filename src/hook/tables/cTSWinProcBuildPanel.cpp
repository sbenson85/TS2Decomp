#include "hook/hooks.h"
#include "ui/cTSWinProcBuildPanel.h"

#pragma comment(linker, "/include:??0cTSWinProcBuildPanel@@QAE@XZ")

namespace {

using Adapters = cTSWinProcBuildPanelAdapters;

const HookSpec kHooks[] = {
    {"cTSWinProcBuildPanel_ctor", 0x63243d, 32, 0xf42cb9b2, const_cast<uint8_t *>(&cTSWinProcBuildPanel_Constructor)},
    {"cTSWinProcBuildPanel_dtor", 0x6325cb, 32, 0x66f2ec22, const_cast<uint8_t *>(&cTSWinProcBuildPanel_Destructor)},
    {"cTSWinProcBuildPanel_DeletingDestructor", 0x632741, 32, 0x041aa329,
     reinterpret_cast<void *>(&Adapters::DeletingDestructor)},
    {"cTSWinProcBuildPanel_Create", 0x6333a1, 32, 0x7f1f4abd, reinterpret_cast<void *>(&cTSWinProcBuildPanel::Create)},
    {"cTSWinProcBuildPanel_QueryInterface", 0x63346c, 32, 0x9034138f,
     reinterpret_cast<void *>(&Adapters::QueryInterface)},
    {"cTSWinProcBuildPanel_DoWinProcMessage", 0x632cc3, 32, 0xb0e84bb3,
     reinterpret_cast<void *>(&Adapters::DoWinProcMessage)},
    {"cTSWinProcBuildPanel_OnGenMessage5", 0x636da8, 32, 0x8e4f7bf8,
     reinterpret_cast<void *>(&Adapters::OnGenMessage5)},
    {"cTSWinProcBuildPanel_OnGenMessage6", 0x637f4a, 32, 0xdaec1d13,
     reinterpret_cast<void *>(&Adapters::OnGenMessage6)},
    {"cTSWinProcBuildPanel_OnCommand", 0x637ee7, 32, 0x5f8baea2, reinterpret_cast<void *>(&Adapters::OnCommand)},
    {"cTSWinProcBuildPanel_UnidentifiedPanel3", 0x63276b, 32, 0x1d718c67,
     reinterpret_cast<void *>(&Adapters::UnidentifiedPanel3)},
    {"cTSWinProcBuildPanel_UnidentifiedPanel4", 0x6334d0, 32, 0x9bddab68,
     reinterpret_cast<void *>(&Adapters::UnidentifiedPanel4)},
    {"cTSWinProcBuildPanel_DoMessage", 0x6327e5, 32, 0xbc303106, reinterpret_cast<void *>(&Adapters::DoMessage)},
};
REGISTER_HOOKS(kHooks);

} // namespace
