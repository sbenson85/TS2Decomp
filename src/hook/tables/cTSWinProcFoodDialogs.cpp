#include "hook/hooks.h"
#include "ui/cTSWinProcFoodJudgingTableDialog.h"
#include "ui/cTSWinProcFridgeStorageDialog.h"
#include "ui/cTSWinProcGrabLeftoverDialog.h"
#include "ui/cTSWinProcJuicerDialog.h"

namespace {

// Everything else of these dialogs is reached through the objects the factories make.
const HookSpec kHooks[] = {
    {"cTSWinProcFridgeStorageDialog_Create", 0x6fd7e2, 32, 0x4cf5c583,
     reinterpret_cast<void *>(&cTSWinProcFridgeStorageDialog::Create)},
    {"cTSWinProcJuicerDialog_Create", 0x70070c, 32, 0x0cc6b784,
     reinterpret_cast<void *>(&cTSWinProcJuicerDialog::Create)},
    {"cTSWinProcGrabLeftoverDialog_Create", 0x700cfe, 32, 0xd1eee7db,
     reinterpret_cast<void *>(&cTSWinProcGrabLeftoverDialog::Create)},
    {"cTSWinProcFoodJudgingTableDialog_Create", 0x7150fc, 32, 0x039ecb6f,
     reinterpret_cast<void *>(&cTSWinProcFoodJudgingTableDialog::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
