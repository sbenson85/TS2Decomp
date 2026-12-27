#include "hook/hooks.h"
#include "ui/cTSKissingPointsParts.h"
#include "ui/cTSUIDialogManager.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSUIDialogManager_Create", 0x6c99f6, 32, 0xe2ecf5fd, reinterpret_cast<void *>(&cTSUIDialogManager::Create)},
    // The dialogs about pets and drawings, still the game's, call it too.
    {"KissingPoints_ShowMessage", 0x7b255d, 32, 0x040875f2, reinterpret_cast<void *>(&kissing_points::ShowMessage)},
};
REGISTER_HOOKS(kHooks);

} // namespace
