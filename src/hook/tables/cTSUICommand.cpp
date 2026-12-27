#include "hook/hooks.h"
#include "ui/cTSUICommand.h"
#include "ui/cTSUICommandTarget.h"
#include "ui/cTSUICommandTargetWindow.h"

extern "C" void cTSUICommandTarget_Destructor();

namespace {

const HookSpec kHooks[] = {
    {"cTSUICommand_Create", 0x73c819, 32, 0xf6e06e81, reinterpret_cast<void *>(&cTSUICommand::Create)},
    {"cTSUICommandTarget_Create", 0x73e335, 32, 0x8c826cb4, reinterpret_cast<void *>(&cTSUICommandTarget::Create)},
    {"cTSUICommandTarget_Destructor", 0x73e08b, 32, 0xb2ad8ab6, reinterpret_cast<void *>(&cTSUICommandTarget_Destructor)},
    {"cTSUICommandTargetWindow_Create", 0x73ed25, 32, 0x4383254f, reinterpret_cast<void *>(&cTSUICommandTargetWindow::Create)},
    {"FindWindowByCaption", 0x73ccff, 32, 0x4ef39780, reinterpret_cast<void *>(&FindWindowByCaption)},
    {"SendWindowMessageValues", 0xb6e1f0, 32, 0xe6670983, reinterpret_cast<void *>(&SendWindowMessageValues)},
    {"FindWindowByIdPath", 0x73cdc4, 32, 0xff21c8e4, reinterpret_cast<void *>(&FindWindowByIdPath)},
};
REGISTER_HOOKS(kHooks);

} // namespace
