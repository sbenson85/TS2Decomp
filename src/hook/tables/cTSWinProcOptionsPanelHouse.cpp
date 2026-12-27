#include "hook/hooks.h"
#include "ui/cTSWinProcOptionsPanelHouse.h"

#pragma comment(linker, "/include:??0cTSWinProcOptionsPanelHouse@@QAE@XZ")

namespace {

using Adapters = cTSWinProcOptionsPanelHouseAdapters;

const HookSpec kHooks[] = {
    {"cTSWinProcOptionsPanelHouse_ctor", 0x6514e0, 32, 0x86f6a2fa,
     const_cast<uint8_t *>(&cTSWinProcOptionsPanelHouse_Constructor)},
    {"cTSWinProcOptionsPanelHouse_dtor", 0x65152b, 32, 0x1b4d0f13,
     const_cast<uint8_t *>(&cTSWinProcOptionsPanelHouse_Destructor)},
    {"cTSWinProcOptionsPanelHouse_DeletingDestructor", 0x65157c, 31, 0x410b31a5,
     reinterpret_cast<void *>(&Adapters::DeletingDestructor)},
    {"cTSWinProcOptionsPanelHouse_Create", 0x65159b, 32, 0x2c10e3d1,
     reinterpret_cast<void *>(&cTSWinProcOptionsPanelHouse::Create)},
    {"cTSWinProcOptionsPanelHouse_QueryInterface", 0x6515de, 32, 0xf155c57b,
     reinterpret_cast<void *>(&Adapters::QueryInterface)},
    {"cTSWinProcOptionsPanelHouse_OnGenMessage5", 0x651795, 32, 0x96525e2d,
     reinterpret_cast<void *>(&Adapters::OnGenMessage5)},
    {"cTSWinProcOptionsPanelHouse_OnButtonClick", 0x6517b7, 32, 0x37587c67,
     reinterpret_cast<void *>(&Adapters::OnButtonClick)},
    {"cTSWinProcOptionsPanelHouse_SelectRadioButton", 0x6516be, 32, 0xf2330194,
     reinterpret_cast<void *>(&Adapters::SelectRadioButton)},
    {"cTSWinProcOptionsPanelHouse_ResetDefaults", 0x651693, 32, 0x122d96af,
     reinterpret_cast<void *>(&Adapters::ResetDefaults)},
    {"cTSWinProcOptionsPanelHouse_Update", 0x651633, 32, 0xfd39e631, reinterpret_cast<void *>(&Adapters::Update)},
};
REGISTER_HOOKS(kHooks);

} // namespace
