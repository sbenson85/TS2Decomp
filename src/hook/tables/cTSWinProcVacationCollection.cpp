#include "hook/hooks.h"
#include "ui/cTSWinProcVacationCollection.h"

#pragma comment(linker, "/include:??0cTSWinProcVacationCollection@@QAE@XZ")

namespace {

using Adapters = cTSWinProcVacationCollectionAdapters;

const HookSpec kHooks[] = {
    {"cTSWinProcVacationCollection_ctor", 0x70bbab, 32, 0x0fd6ee3a,
     const_cast<uint8_t *>(&cTSWinProcVacationCollection_Constructor)},
    {"cTSWinProcVacationCollection_dtor", 0x70bc31, 32, 0x7e2f870a,
     const_cast<uint8_t *>(&cTSWinProcVacationCollection_Destructor)},
    {"cTSWinProcVacationCollection_Create", 0x70bd67, 32, 0x372896cd,
     reinterpret_cast<void *>(&cTSWinProcVacationCollection::Create)},
    {"TokenizeRZString", 0x1ad41d, 32, 0x5c6b1991, reinterpret_cast<void *>(&TokenizeRZString)},
    {"cTSWinProcVacationCollection_QueryInterface", 0x70bea4, 32, 0x8a7149f0,
     reinterpret_cast<void *>(&Adapters::QueryInterface)},
    {"cTSWinProcVacationCollection_DeletingDestructor", 0x70bd48, 31, 0xf552f6bf,
     reinterpret_cast<void *>(&Adapters::DeletingDestructor)},
    {"cTSWinProcVacationCollection_OnGenMessage5", 0x70c279, 32, 0xac7a7805,
     reinterpret_cast<void *>(&Adapters::OnGenMessage5)},
    {"cTSWinProcVacationCollection_OnGenMessage6", 0x70c7fa, 32, 0xcfba3159,
     reinterpret_cast<void *>(&Adapters::OnGenMessage6)},
    {"cTSWinProcVacationCollection_OnButtonClick", 0x70c730, 32, 0xf09ea8ee,
     reinterpret_cast<void *>(&Adapters::OnButtonClick)},
    {"cTSWinProcVacationCollection_Accept", 0x70be8c, 24, 0x83e4d49a, reinterpret_cast<void *>(&Adapters::Accept)},
    {"cTSWinProcVacationCollection_Cancel", 0x70be74, 24, 0x2604e8d3, reinterpret_cast<void *>(&Adapters::Cancel)},
    {"cTSWinProcVacationCollection_LoadDialog", 0x70bdaa, 32, 0xc2b67c22, reinterpret_cast<void *>(&Adapters::LoadDialog)},
    {"cTSWinProcVacationCollection_UpdateLabels", 0x70bfa2, 32, 0x20bfa97a,
     reinterpret_cast<void *>(&Adapters::UpdateLabels)},
    {"cTSWinProcVacationCollection_UpdateStars", 0x70bee9, 32, 0xabf2752e,
     reinterpret_cast<void *>(&Adapters::UpdateStars)},
    {"cTSWinProcVacationCollection_ShowModal", 0x70c149, 32, 0xca03ca71, reinterpret_cast<void *>(&Adapters::ShowModal)},
};
REGISTER_HOOKS(kHooks);

} // namespace
