#include "hook/hooks.h"
#include "ui/cTSWinProcPlaceLotDialog.h"

#pragma comment(linker, "/include:??0cTSWinProcPlaceLotDialog@@QAE@XZ")

namespace {

using Adapters = cTSWinProcPlaceLotDialogAdapters;

const HookSpec kHooks[] = {
    {"cTSWinProcPlaceLotDialog_ctor", 0x7b0796, 32, 0x4459d9e8,
     const_cast<uint8_t *>(&cTSWinProcPlaceLotDialog_Constructor)},
    {"cTSWinProcPlaceLotDialog_dtor", 0x7b07f9, 32, 0xb5f7d8ed,
     const_cast<uint8_t *>(&cTSWinProcPlaceLotDialog_Destructor)},
    {"IsValidLotName", 0x744884, 32, 0x1aa95cff, reinterpret_cast<void *>(&IsValidLotName)},
    {"IsValidNonEmptyName", 0x7448c5, 32, 0x45cf1f46, reinterpret_cast<void *>(&IsValidNonEmptyName)},
    {"cTSWinProcPlaceLotDialog_QueryInterface", 0x7b0d90, 32, 0xa3db5871, reinterpret_cast<void *>(&Adapters::QueryInterface)},
    {"cTSWinProcPlaceLotDialog_DoWinProcMessage", 0x7b0a43, 32, 0xb75cc155,
     reinterpret_cast<void *>(&Adapters::DoWinProcMessage)},
    {"cTSWinProcPlaceLotDialog_DeletingDestructor", 0x7b088f, 31, 0xb2dd4ccb,
     reinterpret_cast<void *>(&Adapters::DeletingDestructor)},
    {"cTSWinProcPlaceLotDialog_OnGenMessage5", 0x7b0fb6, 32, 0x7edf721d,
     reinterpret_cast<void *>(&Adapters::OnGenMessage5)},
    {"cTSWinProcPlaceLotDialog_OnGenMessage6", 0x7b1738, 32, 0x1912fa9f,
     reinterpret_cast<void *>(&Adapters::OnGenMessage6)},
    {"cTSWinProcPlaceLotDialog_OnKeyDown", 0x7b17bf, 32, 0x276c577d, reinterpret_cast<void *>(&Adapters::OnKeyDown)},
    {"cTSWinProcPlaceLotDialog_OnButtonClick", 0x7b13c3, 32, 0xe5255abd,
     reinterpret_cast<void *>(&Adapters::OnButtonClick)},
    {"cTSWinProcPlaceLotDialog_LoadDialog", 0x7b0cbc, 32, 0x607eb3aa, reinterpret_cast<void *>(&Adapters::LoadDialog)},
    {"cTSWinProcPlaceLotDialog_ShowModal", 0x7b0ddd, 32, 0x976554b0, reinterpret_cast<void *>(&Adapters::ShowModal)},
    {"cTSWinProcPlaceLotDialog_GetLotName", 0x7b0d7e, 18, 0x6d1d0f8e, reinterpret_cast<void *>(&Adapters::GetLotName)},
    {"cTSWinProcPlaceLotDialog_IsCommunityLot", 0x7b0c8e, 32, 0x9daf116b, reinterpret_cast<void *>(&Adapters::IsCommunityLot)},
    {"cTSWinProcPlaceLotDialog_FilterMessage", 0x7b08ae, 32, 0xf0837b01, reinterpret_cast<void *>(&Adapters::FilterMessage)},
};
REGISTER_HOOKS(kHooks);

} // namespace
