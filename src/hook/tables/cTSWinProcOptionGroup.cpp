#include "hook/hooks.h"
#include "ui/cTSWinProcOptionGroup.h"

#pragma comment(linker, "/include:??0cTSWinProcOptionGroup@@QAE@XZ")

namespace {

using Adapters = cTSWinProcOptionGroupAdapters;

const HookSpec kHooks[] = {
    {"cTSWinProcOptionGroup_ctor", 0x647309, 32, 0xc18f1524, const_cast<uint8_t *>(&cTSWinProcOptionGroup_Constructor)},
    {"cTSWinProcOptionGroup_dtor", 0x6474b4, 32, 0xf5549230, const_cast<uint8_t *>(&cTSWinProcOptionGroup_Destructor)},
    {"cTSWinProcOptionGroup_Create", 0x647bea, 32, 0x1217c76d, reinterpret_cast<void *>(&cTSWinProcOptionGroup::Create)},
    {"cTSWinProcOptionGroup_QueryInterface", 0x64871f, 32, 0x7d10af32, reinterpret_cast<void *>(&Adapters::QueryInterface)},
    {"cTSWinProcOptionGroup_DoWinProcMessage", 0x647a38, 32, 0x11d62be4,
     reinterpret_cast<void *>(&Adapters::DoWinProcMessage)},
    {"cTSWinProcOptionGroup_DeletingDestructor", 0x647633, 31, 0x2833da2b,
     reinterpret_cast<void *>(&Adapters::DeletingDestructor)},
    {"cTSWinProcOptionGroup_OnGenMessage5", 0x649404, 32, 0x256e8e5e, reinterpret_cast<void *>(&Adapters::OnGenMessage5)},
    {"cTSWinProcOptionGroup_OnGenMessage6", 0x64a6e6, 15, 0x081ad547, reinterpret_cast<void *>(&Adapters::OnGenMessage6)},
    {"cTSWinProcOptionGroup_OnButtonClick", 0x649c97, 32, 0xa34b2d8c, reinterpret_cast<void *>(&Adapters::OnButtonClick)},
    {"cTSWinProcOptionGroup_Update", 0x648806, 32, 0x9046543e, reinterpret_cast<void *>(&Adapters::Update)},
};
REGISTER_HOOKS(kHooks);

} // namespace
