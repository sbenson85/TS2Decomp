#include "hook/hooks.h"
#include "ui/cTSWinProcFillDialog.h"
#include "ui/cTSWinProcFindRoommateDialog.h"
#include "ui/cTSWinProcMakeABabyProgressDialog.h"
#include "ui/cTSWinProcModalSelectionDialog.h"
#include "ui/cTSWinProcPhoneGroupDialog.h"
#include "ui/cTSWinProcProductCustomizationDialog.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSWinProcModalSelectionDialog_Create", 0x6320a4, 32, 0xbfbe00b0,
     reinterpret_cast<void *>(&cTSWinProcModalSelectionDialog::Create)},
    {"cTSWinProcFillDialog_Create", 0x6cc699, 32, 0xa730687b, reinterpret_cast<void *>(&cTSWinProcFillDialog::Create)},
    {"cTSWinProcMakeABabyProgressDialog_Create", 0x6da73d, 32, 0x754a8703,
     reinterpret_cast<void *>(&cTSWinProcMakeABabyProgressDialog::Create)},
    {"cTSWinProcPhoneGroupDialog_Create", 0x6eaae5, 32, 0xc8c482ba,
     reinterpret_cast<void *>(&cTSWinProcPhoneGroupDialog::Create)},
    {"cTSWinProcProductCustomizationDialog_Create", 0x6eb1aa, 32, 0x7a964509,
     reinterpret_cast<void *>(&cTSWinProcProductCustomizationDialog::Create)},
    {"cTSWinProcFindRoommateDialog_Create", 0x71ecbe, 32, 0xb9735f01,
     reinterpret_cast<void *>(&cTSWinProcFindRoommateDialog::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
