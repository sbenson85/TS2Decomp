#include "hook/hooks.h"
#include "ui/cTSWinProcOptionsPanel.h"

#pragma comment(linker, "/include:??0cTSWinProcOptionsPanel@@QAE@XZ")

namespace {

using Adapters = cTSWinProcOptionsPanelAdapters;

const HookSpec kHooks[] = {
    {"cTSWinProcOptionsPanel_ctor", 0x64735b, 32, 0x467eede4,
     const_cast<uint8_t *>(&cTSWinProcOptionsPanel_Constructor)},
    {"cTSWinProcOptionsPanel_dtor", 0x647521, 32, 0x10107d00,
     const_cast<uint8_t *>(&cTSWinProcOptionsPanel_Destructor)},
    {"cTSWinProcOptionsPanel_DeletingDestructor", 0x647652, 31, 0x99b4dc95,
     reinterpret_cast<void *>(&Adapters::DeletingDestructor)},
    {"cTSWinProcOptionsPanel_Create", 0x647c27, 32, 0xc75cecbc,
     reinterpret_cast<void *>(&cTSWinProcOptionsPanel::Create)},
    {"cTSWinProcOptionsPanel_QueryInterface", 0x648764, 32, 0xc50bad18,
     reinterpret_cast<void *>(&Adapters::QueryInterface)},
    {"cTSWinProcOptionsPanel_OnGenMessage5", 0x64986b, 32, 0xd87e5f42,
     reinterpret_cast<void *>(&Adapters::OnGenMessage5)},
    {"cTSWinProcOptionsPanel_OnGenMessage6", 0x64a6f5, 32, 0xb7152af1,
     reinterpret_cast<void *>(&Adapters::OnGenMessage6)},
    {"cTSWinProcOptionsPanel_OnButtonClick", 0x649eef, 32, 0xa7d88b1d,
     reinterpret_cast<void *>(&Adapters::OnButtonClick)},
    {"cTSWinProcOptionsPanel_UnidentifiedPanel4", 0x648a41, 32, 0x9e25f2d4,
     reinterpret_cast<void *>(&Adapters::UnidentifiedPanel4)},
    {"cTSWinProcOptionsPanel_SetShown", 0x6491b9, 32, 0x07e9a79c, reinterpret_cast<void *>(&Adapters::SetShown)},
    {"cTSWinProcOptionsPanel_UnidentifiedPanel11", 0x6476e1, 32, 0xb11edc09,
     reinterpret_cast<void *>(&Adapters::UnidentifiedPanel11)},
    {"cTSWinProcOptionsPanel_UnidentifiedPanel12", 0x64915f, 32, 0x868bed7c,
     reinterpret_cast<void *>(&Adapters::UnidentifiedPanel12)},
    {"cTSWinProcOptionsPanel_DoMessage", 0x64785e, 32, 0x0de46f4e, reinterpret_cast<void *>(&Adapters::DoMessage)},
    {"cTSWinProcOptionsPanel_PostSaveCompleteMessage", 0x647afd, 32, 0x30a9820a,
     reinterpret_cast<void *>(&cTSWinProcOptionsPanel::PostSaveCompleteMessage)},
    {"cTSWinProcOptionsPanel_SetSaveQuitButtonsEnabled", 0x647b83, 32, 0x252d0e3a,
     reinterpret_cast<void *>(&Adapters::SetSaveQuitButtonsEnabled)},
    {"cTSWinProcOptionsPanel_LoadSubPanel", 0x64771e, 32, 0xa80b3f40,
     reinterpret_cast<void *>(&Adapters::LoadSubPanel)},
    {"cTSWinProcOptionsPanel_SelectTab", 0x648adf, 32, 0xa4159089,
     reinterpret_cast<void *>(&Adapters::SelectTab)},
};
REGISTER_HOOKS(kHooks);

} // namespace
