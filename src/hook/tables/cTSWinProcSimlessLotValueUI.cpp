#include "hook/hooks.h"
#include "ui/cTSWinProcSimlessLotValueUI.h"

#pragma comment(linker, "/include:??0cTSWinProcSimlessLotValueUI@@QAE@XZ")

namespace {

using Adapters = cTSWinProcSimlessLotValueUIAdapters;

const HookSpec kHooks[] = {
    {"cTSWinProcSimlessLotValueUI_ctor", 0x62d1e6, 32, 0xac6fd68e,
     const_cast<uint8_t *>(&cTSWinProcSimlessLotValueUI_Constructor)},
    {"cTSWinProcSimlessLotValueUI_dtor", 0x62d26b, 32, 0xcd4d5cba,
     const_cast<uint8_t *>(&cTSWinProcSimlessLotValueUI_Destructor)},
    {"cTSWinProcSimlessLotValueUI_Create", 0x62d322, 32, 0xc097716a,
     reinterpret_cast<void *>(&cTSWinProcSimlessLotValueUI::Create)},
    {"FormatIntegerLocalized", 0x743d7e, 32, 0x7e76a986, reinterpret_cast<void *>(&FormatIntegerLocalized)},
    {"cTSWinProcSimlessLotValueUI_QueryInterface", 0x62d41e, 32, 0x669a52a1,
     reinterpret_cast<void *>(&Adapters::QueryInterface)},
    {"cTSWinProcSimlessLotValueUI_DeletingDestructor", 0x62d2de, 31, 0xf67a74a4,
     reinterpret_cast<void *>(&Adapters::DeletingDestructor)},
    {"cTSWinProcSimlessLotValueUI_OnGenMessage5", 0x62de12, 32, 0xa454c141,
     reinterpret_cast<void *>(&Adapters::OnGenMessage5)},
    {"cTSWinProcSimlessLotValueUI_OnGenMessage6", 0x62df03, 32, 0x3f205e5d,
     reinterpret_cast<void *>(&Adapters::OnGenMessage6)},
    {"cTSWinProcSimlessLotValueUI_OnButtonClick", 0x62de90, 32, 0xe13e4943,
     reinterpret_cast<void *>(&Adapters::OnButtonClick)},
    {"cTSWinProcSimlessLotValueUI_LoadUI", 0x62d38c, 32, 0xc07393db, reinterpret_cast<void *>(&Adapters::LoadUI)},
    {"cTSWinProcSimlessLotValueUI_UpdatePosition", 0x62d3d0, 32, 0x1ed5b910,
     reinterpret_cast<void *>(&Adapters::UpdatePosition)},
    {"cTSWinProcSimlessLotValueUI_Show", 0x62d4f0, 32, 0x1a3e7012, reinterpret_cast<void *>(&Adapters::Show)},
    {"cTSWinProcSimlessLotValueUI_Hide", 0x62d365, 32, 0x03b21cbd, reinterpret_cast<void *>(&Adapters::Hide)},
    {"cTSWinProcSimlessLotValueUI_SetEnabled", 0x62d4c5, 32, 0x0dbd1b87, reinterpret_cast<void *>(&Adapters::SetEnabled)},
    {"cTSWinProcSimlessLotValueUI_SetFlagA", 0x62d470, 32, 0x8c4d4cb9, reinterpret_cast<void *>(&Adapters::SetFlagA)},
    {"cTSWinProcSimlessLotValueUI_SetFlagB", 0x62d49a, 32, 0x08797c44, reinterpret_cast<void *>(&Adapters::SetFlagB)},
    {"cTSWinProcSimlessLotValueUI_CloseModal", 0x62d2fd, 32, 0x6758ccb9, reinterpret_cast<void *>(&Adapters::CloseModal)},
    {"cTSWinProcSimlessLotValueUI_PopulateLotInfo", 0x62d520, 32, 0xcfa20a6d,
     reinterpret_cast<void *>(&Adapters::PopulateLotInfo)},
};
REGISTER_HOOKS(kHooks);

} // namespace
