#include "hook/hooks.h"
#include "ui/cTSWinProcMergeMoveInChoiceDialog.h"

namespace {

using A = cTSWinProcMergeMoveInChoiceDialogAdapters;

// The class but for five bodies the game folds with cTSWinProcPackageChoiceDialog's, overridden in our tables and not
// hooked: 0x79b622 (slot 6), 0x79b7e0 (slot 7), 0x79b822 (slot 15), 0x79b360 (Cancel) and 0x79b373 (FilterMessage).
const HookSpec kHooks[] = {
    {"cTSWinProcMergeMoveInChoiceDialog_Constructor", 0x79b239, 32, 0x72ff1a5d,
     const_cast<uint8_t *>(&cTSWinProcMergeMoveInChoiceDialog_Constructor)},
    {"cTSWinProcMergeMoveInChoiceDialog_Destructor", 0x79b2ab, 32, 0xc6a54f60,
     const_cast<uint8_t *>(&cTSWinProcMergeMoveInChoiceDialog_Destructor)},
    {"cTSWinProcMergeMoveInChoiceDialog_vf5", 0x79b341, 31, 0xb9869eb3,
     reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cTSWinProcMergeMoveInChoiceDialog_QueryInterface", 0x79b4a1, 32, 0xa549ee5f,
     reinterpret_cast<void *>(&A::QueryInterface)},
    {"cTSWinProcMergeMoveInChoiceDialog_vf25", 0x79b6b2, 32, 0x6b33981e, reinterpret_cast<void *>(&A::OnButtonClick)},
    {"cTSWinProcMergeMoveInChoiceDialog_vf8_3", 0x79b3f0, 32, 0x879ee832, reinterpret_cast<void *>(&A::LoadDialog)},
    {"cTSWinProcMergeMoveInChoiceDialog_vf8_4", 0x79b4ee, 32, 0xb4217bfc, reinterpret_cast<void *>(&A::ShowModal)},
};
REGISTER_HOOKS(kHooks);

} // namespace
