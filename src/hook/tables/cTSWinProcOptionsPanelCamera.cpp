#include "hook/hooks.h"
#include "ui/cTSWinProcOptionsPanelCamera.h"

#pragma comment(linker, "/include:??0cTSWinProcOptionsPanelCamera@@QAE@XZ")

namespace {

using Adapters = cTSWinProcOptionsPanelCameraAdapters;

const HookSpec kHooks[] = {
    {"cTSWinProcOptionsPanelCamera_ctor", 0x651834, 32, 0x0dbafebf,
     const_cast<uint8_t *>(&cTSWinProcOptionsPanelCamera_Constructor)},
    {"cTSWinProcOptionsPanelCamera_dtor", 0x6518a8, 32, 0xcdaaf714,
     const_cast<uint8_t *>(&cTSWinProcOptionsPanelCamera_Destructor)},
    {"cTSWinProcOptionsPanelCamera_DeletingDestructor", 0x651941, 31, 0xd5200872,
     reinterpret_cast<void *>(&Adapters::DeletingDestructor)},
    {"cTSWinProcOptionsPanelCamera_Create", 0x651c67, 32, 0xb45189bf,
     reinterpret_cast<void *>(&cTSWinProcOptionsPanelCamera::Create)},
    {"cTSWinProcOptionsPanelCamera_QueryInterface", 0x651cbd, 32, 0x9384f93c,
     reinterpret_cast<void *>(&Adapters::QueryInterface)},
    {"cTSWinProcOptionsPanelCamera_DoWinProcMessage", 0x6519a5, 32, 0x4a6991b2,
     reinterpret_cast<void *>(&Adapters::DoWinProcMessage)},
    {"cTSWinProcOptionsPanelCamera_OnGenMessage5", 0x652750, 32, 0xc9f81af3,
     reinterpret_cast<void *>(&Adapters::OnGenMessage5)},
    {"cTSWinProcOptionsPanelCamera_OnGenMessage6", 0x653216, 32, 0xa450babb,
     reinterpret_cast<void *>(&Adapters::OnGenMessage6)},
    {"cTSWinProcOptionsPanelCamera_OnButtonClick", 0x652a1e, 32, 0x0d68707f,
     reinterpret_cast<void *>(&Adapters::OnButtonClick)},
    {"cTSWinProcOptionsPanelCamera_SelectRadioButton", 0x652569, 32, 0x7fe914fa,
     reinterpret_cast<void *>(&Adapters::SelectRadioButton)},
    {"cTSWinProcOptionsPanelCamera_ResetDefaults", 0x652119, 32, 0x17adc888,
     reinterpret_cast<void *>(&Adapters::ResetDefaults)},
    {"cTSWinProcOptionsPanelCamera_IsDigitChar", 0x651caa, 19, 0xbac7abb7,
     reinterpret_cast<void *>(&Adapters::IsDigitChar)},
    {"cTSWinProcOptionsPanelCamera_Update", 0x651d1a, 32, 0x29a21688, reinterpret_cast<void *>(&Adapters::Update)},
    {"cTSWinProcOptionsPanelCamera_FilterMessage", 0x651968, 32, 0x2d858252,
     reinterpret_cast<void *>(&Adapters::FilterMessage)},
    {"cTSWinProcOptionsPanelCamera_AdjustMaxRecordingSeconds", 0x652671, 32, 0x0ab95de0,
     reinterpret_cast<void *>(&Adapters::AdjustMaxRecordingSeconds)},
};
REGISTER_HOOKS(kHooks);

} // namespace
