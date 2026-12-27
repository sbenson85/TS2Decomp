#include "hook/hooks.h"
#include "ui/cTSWinProcOptionsPanelSound.h"

#pragma comment(linker, "/include:??0cTSWinProcOptionsPanelSound@@QAE@XZ")

namespace {

using Adapters = cTSWinProcOptionsPanelSoundAdapters;

const HookSpec kHooks[] = {
    {"cTSWinProcOptionsPanelSound_ctor", 0x64e05e, 32, 0x720e3dd4,
     const_cast<uint8_t *>(&cTSWinProcOptionsPanelSound_Constructor)},
    {"cTSWinProcOptionsPanelSound_dtor", 0x64e17a, 32, 0xc0a59ec0,
     const_cast<uint8_t *>(&cTSWinProcOptionsPanelSound_Destructor)},
    {"cTSWinProcOptionsPanelSound_DeletingDestructor", 0x64e3f7, 32, 0x130afe69,
     reinterpret_cast<void *>(&Adapters::DeletingDestructor)},
    {"cTSWinProcOptionsPanelSound_Create", 0x64e7c2, 32, 0x8fbb5f8d,
     reinterpret_cast<void *>(&cTSWinProcOptionsPanelSound::Create)},
    {"cTSWinProcOptionsPanelSound_QueryInterface", 0x64e886, 32, 0x4dcd4c78,
     reinterpret_cast<void *>(&Adapters::QueryInterface)},
    {"cTSWinProcOptionsPanelSound_DoWinProcMessage", 0x64e64c, 32, 0xf321a7aa,
     reinterpret_cast<void *>(&Adapters::DoWinProcMessage)},
    {"cTSWinProcOptionsPanelSound_OnGenMessage5", 0x64f582, 32, 0x581ac46b,
     reinterpret_cast<void *>(&Adapters::OnGenMessage5)},
    {"cTSWinProcOptionsPanelSound_OnGenMessage6", 0x650ac6, 32, 0x28ca0f46,
     reinterpret_cast<void *>(&Adapters::OnGenMessage6)},
    {"cTSWinProcOptionsPanelSound_OnCommand", 0x650954, 32, 0x1624842c,
     reinterpret_cast<void *>(&Adapters::OnCommand)},
    {"cTSWinProcOptionsPanelSound_OnButtonClick", 0x64fefb, 32, 0xeedfb4b2,
     reinterpret_cast<void *>(&Adapters::OnButtonClick)},
    {"cTSWinProcOptionsPanelSound_ResetDefaults", 0x64ec93, 32, 0x5fe5844a,
     reinterpret_cast<void *>(&Adapters::ResetDefaults)},
    {"cTSWinProcOptionsPanelSound_SetListMode", 0x64f0fe, 32, 0xf805e8d5,
     reinterpret_cast<void *>(&Adapters::SetListMode)},
    {"cTSWinProcOptionsPanelSound_SelectCategoryButton", 0x64f39a, 32, 0x5a792585,
     reinterpret_cast<void *>(&Adapters::SelectCategoryButton)},
    {"cTSWinProcOptionsPanelSound_SelectStationButton", 0x64f30d, 32, 0x3b0eccb3,
     reinterpret_cast<void *>(&Adapters::SelectStationButton)},
    {"cTSWinProcOptionsPanelSound_SetPreviewActive", 0x64e808, 32, 0xb645a12b,
     reinterpret_cast<void *>(&Adapters::SetPreviewActive)},
    {"cTSWinProcOptionsPanelSound_PlayTrackPreview", 0x64f24c, 32, 0x074dfaec,
     reinterpret_cast<void *>(&Adapters::PlayTrackPreview)},
    {"cTSWinProcOptionsPanelSound_StopTrackPreview", 0x64f2b5, 32, 0x4946b62f,
     reinterpret_cast<void *>(&Adapters::StopTrackPreview)},
    {"cTSWinProcOptionsPanelSound_Update", 0x64e8db, 32, 0x400a433a,
     reinterpret_cast<void *>(&Adapters::Update)},
    {"cTSWinProcOptionsPanelSound_SetShown", 0x64f14d, 32, 0xb9de5db1,
     reinterpret_cast<void *>(&Adapters::SetShown)},
    {"cTSWinProcOptionsPanelSound_DoMessage", 0x64e419, 32, 0xdae35695,
     reinterpret_cast<void *>(&Adapters::DoMessage)},
    {"cTSWinProcOptionsPanelSound_LayoutStationButtons", 0x64f455, 32, 0x045f2de0,
     reinterpret_cast<void *>(&Adapters::LayoutStationButtons)},
    {"cTSWinProcOptionsPanelSound_PostVolumeChangeEvent", 0x64f170, 32, 0x9b321b8d,
     reinterpret_cast<void *>(&Adapters::PostVolumeChangeEvent)},
};
REGISTER_HOOKS(kHooks);

} // namespace
