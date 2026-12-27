#include "hook/hooks.h"
#include "ui/cTSWinObjectDialogWrapper.h"
#include "ui/cTSWinPictureDialog.h"

namespace {

// The game makes both windows through their COM factories only, so every slot, constructor and helper is in effect
// through these.
const HookSpec kHooks[] = {
    {"cTSWinPictureDialog_Create", 0x5c62be, 32, 0x9887bf79, reinterpret_cast<void *>(&cTSWinPictureDialog::Create)},
    {"cTSWinObjectDialogWrapper_Create", 0x5c627b, 32, 0x5c08f694, reinterpret_cast<void *>(&cTSWinObjectDialogWrapper::Create)},
    {"ui_text_LongestWordWidth", 0x7432c8, 32, 0x655674f4, reinterpret_cast<void *>(&ui_text::LongestWordWidth)},
};
REGISTER_HOOKS(kHooks);

} // namespace
